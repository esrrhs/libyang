#include "yang.h"
#include "cpp_schema.h"
#include "sample.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

static int g_fails = 0;

#define CHECK(cond)                                                                     \
	do                                                                              \
	{                                                                               \
		if (!(cond))                                                            \
		{                                                                       \
			fprintf(stderr, "CHECK failed: %s (%s:%d)\n", #cond,            \
				__FILE__, __LINE__);                                    \
			g_fails++;                                                      \
		}                                                                       \
	} while (0)

static void put_u8(std::vector<char> & b, uint8_t v)
{
	b.push_back((char)v);
}

static void put_le16(std::vector<char> & b, uint16_t v)
{
	b.push_back((char)(v & 0xff));
	b.push_back((char)((v >> 8) & 0xff));
}

static void put_le32(std::vector<char> & b, uint32_t v)
{
	put_le16(b, (uint16_t)(v & 0xffffu));
	put_le16(b, (uint16_t)((v >> 16) & 0xffffu));
}

static void put_tag(std::vector<char> & b, uint8_t tag, uint8_t type)
{
	put_u8(b, tag);
	put_u8(b, type);
}

static void test_scalar_roundtrip()
{
	AllScalars src;
	src.Clear();
	src.m_I8 = (int8_t)-128;
	src.m_U8 = 255;
	src.m_I16 = (int16_t)-30000;
	src.m_U16 = 60000;
	src.m_I32 = (int32_t)-2000000000;
	src.m_U32 = 0x12345678u;
	src.m_I64 = (int64_t)(-9223372036854775807LL - 1);
	src.m_U64 = 0x0102030405060708ULL;
	src.m_F32 = 1.5f;
	src.m_F64 = -2.25;

	char buf[256];
	int n = src.Marshal(buf, (int32_t)sizeof(buf));
	CHECK(n > 0);

	// tag 6 (U32) payload must be little-endian 0x12345678
	bool found_le = false;
	for (int i = 0; i + 5 < n; i++)
	{
		if ((uint8_t)buf[i] == 6 && (uint8_t)buf[i + 1] == PDT_uint32
			&& (uint8_t)buf[i + 2] == 0x78 && (uint8_t)buf[i + 3] == 0x56
			&& (uint8_t)buf[i + 4] == 0x34 && (uint8_t)buf[i + 5] == 0x12)
		{
			found_le = true;
			break;
		}
	}
	CHECK(found_le);

	AllScalars dst;
	dst.Clear();
	CHECK(dst.Unmarshal(buf, n) == 0);
	CHECK(dst.m_I8 == src.m_I8);
	CHECK(dst.m_U8 == src.m_U8);
	CHECK(dst.m_I16 == src.m_I16);
	CHECK(dst.m_U16 == src.m_U16);
	CHECK(dst.m_I32 == src.m_I32);
	CHECK(dst.m_U32 == src.m_U32);
	CHECK(dst.m_I64 == src.m_I64);
	CHECK(dst.m_U64 == src.m_U64);
	CHECK(dst.m_F32 == src.m_F32);
	CHECK(dst.m_F64 == src.m_F64);

	// int8 extremes
	src.m_I8 = 127;
	n = src.Marshal(buf, (int32_t)sizeof(buf));
	CHECK(n > 0);
	dst.Clear();
	CHECK(dst.Unmarshal(buf, n) == 0);
	CHECK(dst.m_I8 == 127);

	src.m_I8 = -1;
	n = src.Marshal(buf, (int32_t)sizeof(buf));
	CHECK(n > 0);
	dst.Clear();
	CHECK(dst.Unmarshal(buf, n) == 0);
	CHECK(dst.m_I8 == (int8_t)-1);
}

static void test_short_string_reuse()
{
	WithString src;
	src.Clear();
	strcpy(src.m_Name, "hello-world");
	src.m_Val = 7;

	char buf[64];
	int n = src.Marshal(buf, (int32_t)sizeof(buf));
	CHECK(n > 0);

	WithString shorter;
	shorter.Clear();
	strcpy(shorter.m_Name, "hi");
	shorter.m_Val = 7;
	char buf2[64];
	int n2 = shorter.Marshal(buf2, (int32_t)sizeof(buf2));
	CHECK(n2 > 0);

	WithString dst;
	dst.Clear();
	CHECK(dst.Unmarshal(buf, n) == 0);
	CHECK(strcmp(dst.m_Name, "hello-world") == 0);

	// Reuse the same object to decode a shorter string.
	CHECK(dst.Unmarshal(buf2, n2) == 0);
	CHECK(strcmp(dst.m_Name, "hi") == 0);
	CHECK(strlen(dst.m_Name) == 2);
}

static void test_struct_type_mismatch_and_corrupt()
{
	Outer o;
	o.Clear();
	o.m_Inner.m_X = 99;
	o.m_Y = 0;

	// tag 1 is uint32 instead of struct, then a valid Y
	std::vector<char> buf;
	put_tag(buf, 1, PDT_uint32);
	put_le32(buf, 0xAABBCCDDu);
	put_tag(buf, 2, PDT_uint32);
	put_le32(buf, 7);

	CHECK(o.Unmarshal(buf.data(), (int32_t)buf.size()) == 0);
	CHECK(o.m_Inner.m_X == 99); // skipped, not overwritten
	CHECK(o.m_Y == 7u);

	// truncated nested payload must fail
	Outer o2;
	o2.Clear();
	std::vector<char> bad;
	put_tag(bad, 1, PDT_Struct);
	put_le16(bad, 3);
	put_tag(bad, 1, PDT_uint32);
	put_u8(bad, 0x01); // truncated uint32
	CHECK(o2.Unmarshal(bad.data(), (int32_t)bad.size()) == -1);

	// declared struct length longer than remaining bytes
	Outer o3;
	o3.Clear();
	std::vector<char> shortlen;
	put_tag(shortlen, 1, PDT_Struct);
	put_le16(shortlen, 20);
	put_u8(shortlen, 1);
	CHECK(o3.Unmarshal(shortlen.data(), (int32_t)shortlen.size()) == -1);
}

static void test_union_errors()
{
	MsgPara p;
	p.Clear();
	p.m_Type = TEST_CASE_A;
	p.m_CaseA.m_A = 42;

	// missing discriminator
	CHECK(p.Unmarshal("", 0) == -1);
	CHECK(p.m_Type == TEST_CASE_A);
	CHECK(p.m_CaseA.m_A == 42u);

	// type present, payload missing
	std::vector<char> notail;
	put_tag(notail, 1, PDT_int32);
	put_le32(notail, (uint32_t)TEST_CASE_B);
	CHECK(p.Unmarshal(notail.data(), (int32_t)notail.size()) == -1);
	CHECK(p.m_Type == TEST_CASE_A);
	CHECK(p.m_CaseA.m_A == 42u);

	// type present, truncated payload
	std::vector<char> trunc;
	put_tag(trunc, 1, PDT_int32);
	put_le32(trunc, (uint32_t)TEST_CASE_B);
	put_tag(trunc, 2, PDT_Struct);
	put_le16(trunc, 10);
	put_u8(trunc, 1);
	CHECK(p.Unmarshal(trunc.data(), (int32_t)trunc.size()) == -1);
	CHECK(p.m_Type == TEST_CASE_A);

	// unknown case id
	std::vector<char> unknown;
	put_tag(unknown, 1, PDT_int32);
	put_le32(unknown, 99);
	CHECK(p.Unmarshal(unknown.data(), (int32_t)unknown.size()) == -1);
	CHECK(p.m_Type == TEST_CASE_A);

	// successful switch to B must commit type and payload together
	MsgPara src;
	src.Clear();
	src.m_Type = TEST_CASE_B;
	src.m_CaseB.m_B = 123;
	char enc[64];
	int n = src.Marshal(enc, (int32_t)sizeof(enc));
	CHECK(n > 0);
	CHECK(p.Unmarshal(enc, n) == 0);
	CHECK(p.m_Type == TEST_CASE_B);
	CHECK(p.m_CaseB.m_B == 123u);
}

static void test_length_limits()
{
	BigStr * src = new BigStr();
	src->Clear();
	memset(src->m_Data, 'A', 65535);
	src->m_Data[65535] = 0;

	std::vector<char> buf(65535 + 32);
	int n = src->Marshal(buf.data(), (int32_t)buf.size());
	CHECK(n == 2 + 2 + 65535);

	BigStr * dst = new BigStr();
	dst->Clear();
	CHECK(dst->Unmarshal(buf.data(), n) == 0);
	CHECK(strlen(dst->m_Data) == 65535);
	CHECK(dst->m_Data[0] == 'A');
	CHECK(dst->m_Data[65534] == 'A');
	CHECK(dst->m_Data[65535] == 0);

	memset(src->m_Data, 'B', 65536);
	src->m_Data[65536] = 0;
	CHECK(src->Marshal(buf.data(), (int32_t)buf.size()) == -1);

	NestedBig * nested = new NestedBig();
	nested->Clear();
	memset(nested->m_Inner.m_Data, 'C', 65535);
	nested->m_Inner.m_Data[65535] = 0;
	CHECK(nested->Marshal(buf.data(), (int32_t)buf.size()) == -1);

	delete nested;
	delete dst;
	delete src;
}

static void test_short_buffer()
{
	AllScalars src;
	src.Clear();
	src.m_U32 = 1;
	char tiny[3];
	CHECK(src.Marshal(tiny, (int32_t)sizeof(tiny)) == -1);

	char buf[256];
	int n = src.Marshal(buf, (int32_t)sizeof(buf));
	CHECK(n > 3);
	AllScalars dst;
	dst.Clear();
	CHECK(dst.Unmarshal(buf, 1) == -1);
	// tag + type without the int8 payload is a truncated known field
	CHECK(dst.Unmarshal(buf, 2) == -1);
}

static void test_unknown_tag()
{
	AllScalars src;
	src.Clear();
	src.m_I8 = 9;
	src.m_U32 = 0x11u;

	char core[128];
	int n = src.Marshal(core, (int32_t)sizeof(core));
	CHECK(n > 0);

	std::vector<char> buf(core, core + n);
	put_tag(buf, 99, PDT_uint8);
	put_u8(buf, 7);
	put_tag(buf, 100, PDT_String);
	put_le16(buf, 3);
	buf.push_back('a');
	buf.push_back('b');
	buf.push_back('c');

	AllScalars dst;
	dst.Clear();
	CHECK(dst.Unmarshal(buf.data(), (int32_t)buf.size()) == 0);
	CHECK(dst.m_I8 == 9);
	CHECK(dst.m_U32 == 0x11u);

	// unknown wire type is corruption, not a skippable field
	std::vector<char> bad;
	put_tag(bad, 99, 255);
	put_u8(bad, 0);
	AllScalars dst2;
	dst2.Clear();
	CHECK(dst2.Unmarshal(bad.data(), (int32_t)bad.size()) == -1);
}

static void test_array_and_sample()
{
	WithArray a;
	a.Clear();
	a.m_ItemNum = 3;
	a.m_Items[0] = 10;
	a.m_Items[1] = 20;
	a.m_Items[2] = 30;
	char buf[128];
	int n = a.Marshal(buf, (int32_t)sizeof(buf));
	CHECK(n > 0);
	WithArray b;
	b.Clear();
	CHECK(b.Unmarshal(buf, n) == 0);
	CHECK(b.m_ItemNum == 3);
	CHECK(b.m_Items[0] == 10u);
	CHECK(b.m_Items[1] == 20u);
	CHECK(b.m_Items[2] == 30u);

	CSReqLogin login;
	login.Clear();
	strcpy(login.m_Acc, "alice");
	strcpy(login.m_Pwd, "secret");
	n = login.Marshal(buf, (int32_t)sizeof(buf));
	CHECK(n > 0);
	CSReqLogin out;
	out.Clear();
	CHECK(out.Unmarshal(buf, n) == 0);
	CHECK(strcmp(out.m_Acc, "alice") == 0);
	CHECK(strcmp(out.m_Pwd, "secret") == 0);
}

int main()
{
	test_scalar_roundtrip();
	test_short_string_reuse();
	test_struct_type_mismatch_and_corrupt();
	test_union_errors();
	test_length_limits();
	test_short_buffer();
	test_unknown_tag();
	test_array_and_sample();

	if (g_fails)
	{
		fprintf(stderr, "%d check(s) failed\n", g_fails);
		return 1;
	}
	printf("all C++ tests passed\n");
	return 0;
}
