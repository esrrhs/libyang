package main

import (
	"fmt"
	"strconv"
	"strings"
	"unicode"
)

type schemaIndex struct {
	enumNames   map[string]int
	structNames map[string]Struct
	structOrder map[string]int
	constVals   map[string]int64
	enumMembers map[string]string
}

func isIdent(s string) bool {
	if s == "" {
		return false
	}
	for i, r := range s {
		if i == 0 {
			if !unicode.IsLetter(r) && r != '_' {
				return false
			}
			continue
		}
		if !unicode.IsLetter(r) && !unicode.IsDigit(r) && r != '_' {
			return false
		}
	}
	return true
}

func parseIntValue(s string) (int64, error) {
	s = strings.TrimSpace(s)
	if s == "" {
		return 0, fmt.Errorf("empty value")
	}
	return strconv.ParseInt(s, 0, 64)
}

func buildSchemaIndex(s *Schema) (*schemaIndex, error) {
	idx := &schemaIndex{
		enumNames:   map[string]int{},
		structNames: map[string]Struct{},
		structOrder: map[string]int{},
		constVals:   map[string]int64{},
		enumMembers: map[string]string{},
	}
	for i, item := range s.Items {
		switch v := item.(type) {
		case Enum:
			if !isIdent(v.Name) {
				return nil, fmt.Errorf("enum #%d: invalid name %q", i+1, v.Name)
			}
			if _, ok := idx.enumNames[v.Name]; ok {
				return nil, fmt.Errorf("duplicate name %q", v.Name)
			}
			if _, ok := idx.structNames[v.Name]; ok {
				return nil, fmt.Errorf("duplicate name %q", v.Name)
			}
			idx.enumNames[v.Name] = i
			seen := map[string]bool{}
			for _, m := range v.Members {
				if !isIdent(m.Name) {
					return nil, fmt.Errorf("enum %s: invalid member name %q", v.Name, m.Name)
				}
				if seen[m.Name] {
					return nil, fmt.Errorf("enum %s: duplicate member name %q", v.Name, m.Name)
				}
				if other, ok := idx.enumMembers[m.Name]; ok {
					return nil, fmt.Errorf("enum member %q is already defined in enum %s", m.Name, other)
				}
				val, err := parseIntValue(m.Type)
				if err != nil {
					return nil, fmt.Errorf("enum %s: member %s: value %q is not an integer", v.Name, m.Name, m.Type)
				}
				seen[m.Name] = true
				idx.enumMembers[m.Name] = v.Name
				idx.constVals[m.Name] = val
			}
		case Struct:
			if !isIdent(v.Name) {
				return nil, fmt.Errorf("struct #%d: invalid name %q", i+1, v.Name)
			}
			if _, ok := idx.enumNames[v.Name]; ok {
				return nil, fmt.Errorf("duplicate name %q", v.Name)
			}
			if _, ok := idx.structNames[v.Name]; ok {
				return nil, fmt.Errorf("duplicate name %q", v.Name)
			}
			idx.structNames[v.Name] = v
			idx.structOrder[v.Name] = i
		}
	}
	return idx, nil
}

func (idx *schemaIndex) resolvePositiveLength(expr, where string) error {
	expr = strings.TrimSpace(expr)
	if expr == "" {
		return fmt.Errorf("%s: length is required and must be positive", where)
	}
	if v, err := parseIntValue(expr); err == nil {
		if v <= 0 {
			return fmt.Errorf("%s: length %s is not positive", where, expr)
		}
		return nil
	}
	if !isIdent(expr) {
		return fmt.Errorf("%s: length %q is not a number or defined constant", where, expr)
	}
	v, ok := idx.constVals[expr]
	if !ok {
		return fmt.Errorf("%s: length %q is not a number or defined constant", where, expr)
	}
	if v <= 0 {
		return fmt.Errorf("%s: length constant %s is not positive", where, expr)
	}
	return nil
}

func (idx *schemaIndex) resolveTag(expr, where string) (int64, error) {
	expr = strings.TrimSpace(expr)
	if expr == "" {
		return 0, fmt.Errorf("%s: tag is required and must be in 1-255", where)
	}
	var v int64
	if n, err := parseIntValue(expr); err == nil {
		v = n
	} else if isIdent(expr) {
		n, ok := idx.constVals[expr]
		if !ok {
			return 0, fmt.Errorf("%s: tag %q is not a number or defined constant", where, expr)
		}
		v = n
	} else {
		return 0, fmt.Errorf("%s: tag %q is not a number or defined constant", where, expr)
	}
	if v < 1 || v > 255 {
		return v, fmt.Errorf("%s: tag %s is out of range (1-255)", where, expr)
	}
	return v, nil
}

func (idx *schemaIndex) checkType(typeName, where string, at int) error {
	if typeName == "char" || isNormalType(typeName) {
		return nil
	}
	if !isIdent(typeName) {
		return fmt.Errorf("%s: unknown type %q", where, typeName)
	}
	st, ok := idx.structNames[typeName]
	if !ok {
		return fmt.Errorf("%s: unknown type %q", where, typeName)
	}
	if idx.structOrder[st.Name] >= at {
		return fmt.Errorf("%s: type %q is not defined before use", where, typeName)
	}
	return nil
}

// ValidateSchema reports semantic errors in a parsed schema, with field-level diagnostics.
func ValidateSchema(s *Schema) error {
	if s == nil {
		return fmt.Errorf("schema is nil")
	}
	idx, err := buildSchemaIndex(s)
	if err != nil {
		return err
	}
	for i, item := range s.Items {
		st, ok := item.(Struct)
		if !ok {
			continue
		}
		if st.Type != "" && st.Type != "union" {
			return fmt.Errorf("struct %s: unsupported type %q", st.Name, st.Type)
		}
		if st.Type == "union" {
			if err := validateUnion(st, idx, i); err != nil {
				return err
			}
			continue
		}
		if err := validateNormalStruct(st, idx, i); err != nil {
			return err
		}
	}
	return nil
}

func validateNormalStruct(st Struct, idx *schemaIndex, at int) error {
	names := map[string]bool{}
	tags := map[int64]string{}
	for _, m := range st.Members {
		where := fmt.Sprintf("struct %s: member %s", st.Name, m.Name)
		if !isIdent(m.Name) {
			return fmt.Errorf("struct %s: invalid member name %q", st.Name, m.Name)
		}
		if names[m.Name] {
			return fmt.Errorf("struct %s: duplicate member name %q", st.Name, m.Name)
		}
		names[m.Name] = true

		if m.Ref != "" {
			if !isIdent(m.Ref) {
				return fmt.Errorf("%s: invalid ref name %q", where, m.Ref)
			}
			if names[m.Ref] {
				return fmt.Errorf("%s: ref %q conflicts with another field name", where, m.Ref)
			}
			names[m.Ref] = true
		}

		tag, err := idx.resolveTag(m.Tag, where)
		if err != nil {
			return err
		}
		if other, ok := tags[tag]; ok {
			return fmt.Errorf("struct %s: duplicate tag %s on members %s and %s", st.Name, m.Tag, other, m.Name)
		}
		tags[tag] = m.Name

		if m.Type == "char" {
			if m.Ref != "" {
				return fmt.Errorf("%s: char field must not have ref", where)
			}
			if err := idx.resolvePositiveLength(m.Length, where); err != nil {
				return err
			}
			continue
		}

		if m.Length != "" {
			if m.Ref == "" {
				return fmt.Errorf("%s: array missing ref", where)
			}
			if err := idx.resolvePositiveLength(m.Length, where); err != nil {
				return err
			}
			if err := idx.checkType(m.Type, where, at); err != nil {
				return err
			}
			continue
		}

		if m.Ref != "" {
			return fmt.Errorf("%s: ref is only valid on arrays", where)
		}
		if err := idx.checkType(m.Type, where, at); err != nil {
			return err
		}
	}
	return nil
}

func validateUnion(st Struct, idx *schemaIndex, at int) error {
	if len(st.Members) == 0 {
		return fmt.Errorf("union %s: at least one member is required", st.Name)
	}
	names := map[string]bool{}
	refs := map[string]string{}
	for _, m := range st.Members {
		where := fmt.Sprintf("union %s: member %s", st.Name, m.Name)
		if !isIdent(m.Name) {
			return fmt.Errorf("union %s: invalid member name %q", st.Name, m.Name)
		}
		if names[m.Name] {
			return fmt.Errorf("union %s: duplicate member name %q", st.Name, m.Name)
		}
		names[m.Name] = true
		if m.Length != "" {
			return fmt.Errorf("%s: union members must not have length", where)
		}
		if strings.TrimSpace(m.Ref) == "" {
			return fmt.Errorf("%s: missing case ref", where)
		}
		if !isIdent(m.Ref) {
			return fmt.Errorf("%s: invalid case ref %q", where, m.Ref)
		}
		if _, ok := idx.constVals[m.Ref]; !ok {
			return fmt.Errorf("%s: case ref %q is not a defined enum member", where, m.Ref)
		}
		if other, ok := refs[m.Ref]; ok {
			return fmt.Errorf("union %s: duplicate case ref %s on members %s and %s", st.Name, m.Ref, other, m.Name)
		}
		refs[m.Ref] = m.Name
		if m.Type == "char" || isNormalType(m.Type) {
			return fmt.Errorf("%s: member type %q must be a struct", where, m.Type)
		}
		if err := idx.checkType(m.Type, where, at); err != nil {
			return err
		}
	}
	return nil
}
