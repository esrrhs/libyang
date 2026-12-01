package main

import (
	"bytes"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"testing"
)

func TestVersionNotEmpty(t *testing.T) {
	if Version == "" {
		t.Fatal("Version should not be empty")
	}
}

func TestGenerateSample(t *testing.T) {
	dir := t.TempDir()
	out := filepath.Join(dir, "sample.h")
	if err := GenerateFile("sample.xml", out); err != nil {
		t.Fatal(err)
	}
	got, err := os.ReadFile(out)
	if err != nil {
		t.Fatal(err)
	}
	text := string(got)

	mustContain := []string{
		"#include \"yang.h\"",
		"enum MsgID",
		"CS_REQ_LOGIN = 1",
		"SC_RES_LOGIN = 2",
		"enum ConstDefine",
		"ACC_LEN = 32",
		"struct AccInfo",
		"MARSHAL_STRING(1, m_Acc, ACC_LEN)",
		"MARSHAL_NORMAL(2, m_diamond)",
		"struct FriendInfo",
		"uint16_t m_FriendNum",
		"uint64_t m_Friend[FRIEND_LEN]",
		"struct RoleInfo",
		"FriendInfo m_FriendInfo[FRIEND_LEN]",
		"struct CSReqLogin",
		"struct SCResLogin",
		"struct NetMsgHead",
		"struct NetMsgPara",
		"case CS_REQ_LOGIN",
		"case SC_RES_LOGIN",
		"struct NetMsg",
		"MARSHAL_STRUCT(1, m_NetMsgHead)",
		"MARSHAL_STRUCT(2, m_NetMsgPara)",
		"UNMARSHAL_STRUCT(2, m_AccInfo)",
		"EXPECT_TAG(1)",
		"int32_t typ = 0",
		"UNMARSHAL_NORMAL(1, typ)",
		"CSReqLogin tmp",
		"if (!ok)",
		"m_Type = typ",
	}
	for _, s := range mustContain {
		if !strings.Contains(text, s) {
			t.Fatalf("generated header missing %q", s)
		}
	}

	if strings.Count(text, "struct ") < 8 {
		t.Fatalf("expected at least 8 structs, got fewer")
	}
}

func TestSampleHeaderGolden(t *testing.T) {
	dir := t.TempDir()
	out := filepath.Join(dir, "sample.h")
	if err := GenerateFile("sample.xml", out); err != nil {
		t.Fatal(err)
	}
	got, err := os.ReadFile(out)
	if err != nil {
		t.Fatal(err)
	}
	want, err := os.ReadFile("sample.h")
	if err != nil {
		t.Fatal(err)
	}
	if !bytes.Equal(want, got) {
		t.Fatal("sample.h is stale; regenerate with: go run . sample.xml sample.h")
	}
}

func TestParsePreservesOrder(t *testing.T) {
	f, err := os.Open("sample.xml")
	if err != nil {
		t.Fatal(err)
	}
	defer f.Close()
	schema, err := ParseSchemaXML(f)
	if err != nil {
		t.Fatal(err)
	}
	if len(schema.Items) < 2 {
		t.Fatalf("expected items, got %d", len(schema.Items))
	}
	if _, ok := schema.Items[0].(Enum); !ok {
		t.Fatalf("first item should be enum, got %T", schema.Items[0])
	}
}

func TestIsNormalType(t *testing.T) {
	if !isNormalType("uint32_t") {
		t.Fatal("uint32_t should be normal")
	}
	if isNormalType("char") {
		t.Fatal("char should not be normal")
	}
	if isNormalType("AccInfo") {
		t.Fatal("struct type should not be normal")
	}
}

func TestValidateSampleXML(t *testing.T) {
	f, err := os.Open("sample.xml")
	if err != nil {
		t.Fatal(err)
	}
	defer f.Close()
	schema, err := ParseSchemaXML(f)
	if err != nil {
		t.Fatal(err)
	}
	if err := ValidateSchema(schema); err != nil {
		t.Fatalf("sample.xml should validate: %v", err)
	}
}

func parseAndValidate(xmlBody string) error {
	schema, err := ParseSchemaXML(strings.NewReader(xmlBody))
	if err != nil {
		return err
	}
	return ValidateSchema(schema)
}

func wrapSchema(body string) string {
	return `<?xml version="1.0" encoding="utf-8"?><result>` + body + `</result>`
}

const validPrelude = `
	<enum name="Consts" comment="c">
		<member name="NAME_LEN" type="32" comment="n"/>
		<member name="ZERO_LEN" type="0" comment="z"/>
		<member name="CASE_A" type="1" comment="a"/>
	</enum>
	<struct name="Inner" comment="inner">
		<member name="X" type="uint32_t" comment="x" tag="1"/>
	</struct>
`

func TestValidateErrorPaths(t *testing.T) {
	cases := []struct {
		name    string
		body    string
		wantSub string
	}{
		{
			name:    "tag zero",
			body:    validPrelude + `<struct name="S" comment="s"><member name="A" type="uint32_t" comment="a" tag="0"/></struct>`,
			wantSub: "tag 0 is out of range",
		},
		{
			name:    "tag 256",
			body:    validPrelude + `<struct name="S" comment="s"><member name="A" type="uint32_t" comment="a" tag="256"/></struct>`,
			wantSub: "tag 256 is out of range",
		},
		{
			name:    "duplicate tag",
			body:    validPrelude + `<struct name="S" comment="s"><member name="A" type="uint32_t" comment="a" tag="1"/><member name="B" type="uint32_t" comment="b" tag="1"/></struct>`,
			wantSub: "duplicate tag",
		},
		{
			name:    "duplicate member name",
			body:    validPrelude + `<struct name="S" comment="s"><member name="A" type="uint32_t" comment="a" tag="1"/><member name="A" type="uint32_t" comment="b" tag="2"/></struct>`,
			wantSub: "duplicate member name",
		},
		{
			name:    "duplicate struct name",
			body:    validPrelude + `<struct name="Inner" comment="dup"><member name="A" type="uint32_t" comment="a" tag="1"/></struct>`,
			wantSub: "duplicate name",
		},
		{
			name:    "duplicate enum member",
			body:    `<enum name="A" comment="a"><member name="X" type="1" comment="x"/></enum><enum name="B" comment="b"><member name="X" type="2" comment="x"/></enum>`,
			wantSub: "already defined",
		},
		{
			name:    "char missing length",
			body:    validPrelude + `<struct name="S" comment="s"><member name="A" type="char" comment="a" tag="1"/></struct>`,
			wantSub: "length is required",
		},
		{
			name:    "char length zero",
			body:    validPrelude + `<struct name="S" comment="s"><member name="A" type="char" length="0" comment="a" tag="1"/></struct>`,
			wantSub: "not positive",
		},
		{
			name:    "char length negative",
			body:    validPrelude + `<struct name="S" comment="s"><member name="A" type="char" length="-1" comment="a" tag="1"/></struct>`,
			wantSub: "not positive",
		},
		{
			name:    "char length zero constant",
			body:    validPrelude + `<struct name="S" comment="s"><member name="A" type="char" length="ZERO_LEN" comment="a" tag="1"/></struct>`,
			wantSub: "not positive",
		},
		{
			name:    "array missing ref",
			body:    validPrelude + `<struct name="S" comment="s"><member name="A" type="uint32_t" length="4" comment="a" tag="1"/></struct>`,
			wantSub: "array missing ref",
		},
		{
			name:    "unknown type",
			body:    validPrelude + `<struct name="S" comment="s"><member name="A" type="NoSuch" comment="a" tag="1"/></struct>`,
			wantSub: "unknown type",
		},
		{
			name:    "undefined length constant",
			body:    validPrelude + `<struct name="S" comment="s"><member name="A" type="char" length="MISSING" comment="a" tag="1"/></struct>`,
			wantSub: "not a number or defined constant",
		},
		{
			name:    "missing tag",
			body:    validPrelude + `<struct name="S" comment="s"><member name="A" type="uint32_t" comment="a"/></struct>`,
			wantSub: "tag is required",
		},
		{
			name:    "ref name conflict",
			body:    validPrelude + `<struct name="S" comment="s"><member name="Count" type="uint32_t" comment="c" tag="1"/><member name="A" type="uint32_t" length="4" ref="Count" comment="a" tag="2"/></struct>`,
			wantSub: "conflicts with another field name",
		},
		{
			name:    "union missing ref",
			body:    validPrelude + `<struct name="U" comment="u" type="union"><member name="A" type="Inner" comment="a"/></struct>`,
			wantSub: "missing case ref",
		},
		{
			name:    "union unknown type",
			body:    validPrelude + `<struct name="U" comment="u" type="union"><member name="A" type="NoSuch" ref="CASE_A" comment="a"/></struct>`,
			wantSub: "unknown type",
		},
		{
			name:    "union ref not enum member",
			body:    validPrelude + `<struct name="U" comment="u" type="union"><member name="A" type="Inner" ref="NOT_A_CASE" comment="a"/></struct>`,
			wantSub: "not a defined enum member",
		},
		{
			name:    "union member not struct",
			body:    validPrelude + `<struct name="U" comment="u" type="union"><member name="A" type="uint32_t" ref="CASE_A" comment="a"/></struct>`,
			wantSub: "must be a struct",
		},
		{
			name:    "type used before definition",
			body:    `<struct name="Outer" comment="o"><member name="I" type="Later" comment="i" tag="1"/></struct><struct name="Later" comment="l"><member name="X" type="uint32_t" comment="x" tag="1"/></struct>`,
			wantSub: "not defined before use",
		},
	}

	for _, tc := range cases {
		t.Run(tc.name, func(t *testing.T) {
			err := parseAndValidate(wrapSchema(tc.body))
			if err == nil {
				t.Fatalf("expected error containing %q", tc.wantSub)
			}
			if !strings.Contains(err.Error(), tc.wantSub) {
				t.Fatalf("error %q does not contain %q", err.Error(), tc.wantSub)
			}
		})
	}
}

func TestValidateSymbolicLengthOK(t *testing.T) {
	body := wrapSchema(validPrelude + `<struct name="S" comment="s"><member name="A" type="char" length="NAME_LEN" comment="a" tag="1"/><member name="B" type="Inner" length="4" ref="BNum" comment="b" tag="2"/></struct>`)
	if err := parseAndValidate(body); err != nil {
		t.Fatalf("symbolic lengths should be accepted: %v", err)
	}
}

func TestInvalidXML(t *testing.T) {
	dir := t.TempDir()
	path := filepath.Join(dir, "bad.xml")
	if err := os.WriteFile(path, []byte(`<result><enum name="X"`), 0o644); err != nil {
		t.Fatal(err)
	}
	if err := GenerateFile(path, filepath.Join(dir, "out.h")); err == nil {
		t.Fatal("expected parse error for invalid XML")
	}
}

func TestGenerateFileRejectsInvalidSchema(t *testing.T) {
	dir := t.TempDir()
	path := filepath.Join(dir, "bad.xml")
	xml := wrapSchema(`<struct name="S" comment="s"><member name="A" type="uint32_t" comment="a" tag="0"/></struct>`)
	if err := os.WriteFile(path, []byte(xml), 0o644); err != nil {
		t.Fatal(err)
	}
	err := GenerateFile(path, filepath.Join(dir, "out.h"))
	if err == nil {
		t.Fatal("expected validation error")
	}
	if !strings.Contains(err.Error(), "tag 0 is out of range") {
		t.Fatalf("unexpected error: %v", err)
	}
}

func TestCppRuntime(t *testing.T) {
	cxx := os.Getenv("CXX")
	if cxx == "" {
		if _, err := exec.LookPath("c++"); err != nil {
			if _, err2 := exec.LookPath("g++"); err2 != nil {
				t.Skip("no C++ compiler")
			}
		}
	}
	cmd := exec.Command("bash", "./run_cpp_tests.sh")
	out, err := cmd.CombinedOutput()
	t.Logf("%s", out)
	if err != nil {
		t.Fatalf("C++ tests failed: %v", err)
	}
}
