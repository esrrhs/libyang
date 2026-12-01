#pragma once

#include <stdint.h>
#include <string.h>
#include <cassert>

// Maximum payload length encoded in a uint16 little-endian length field
// (strings and nested structs). Larger payloads are rejected on Marshal.
static const uint32_t YANG_MAX_PAYLOAD = 65535u;

enum ProtoDataType
{
	PDT_int8,
	PDT_uint8,
	PDT_int16,
	PDT_uint16,
	PDT_int32,
	PDT_uint32,
	PDT_int64,
	PDT_uint64,
	PDT_float,
	PDT_double,
	PDT_String,
	PDT_Struct,
};

// Wire integers and lengths are little-endian. Floats and doubles are IEEE-754
// binary32/binary64 with their in-memory bits written as little-endian.
// memcpy is used throughout so unaligned buffers are well-defined.

static inline void __yang_write_u8(char * buffer, uint8_t v)
{
	memcpy(buffer, &v, 1);
}

static inline void __yang_write_le16(char * buffer, uint16_t v)
{
	uint8_t b[2];
	b[0] = (uint8_t)(v);
	b[1] = (uint8_t)(v >> 8);
	memcpy(buffer, b, 2);
}

static inline void __yang_write_le32(char * buffer, uint32_t v)
{
	uint8_t b[4];
	b[0] = (uint8_t)(v);
	b[1] = (uint8_t)(v >> 8);
	b[2] = (uint8_t)(v >> 16);
	b[3] = (uint8_t)(v >> 24);
	memcpy(buffer, b, 4);
}

static inline void __yang_write_le64(char * buffer, uint64_t v)
{
	uint8_t b[8];
	b[0] = (uint8_t)(v);
	b[1] = (uint8_t)(v >> 8);
	b[2] = (uint8_t)(v >> 16);
	b[3] = (uint8_t)(v >> 24);
	b[4] = (uint8_t)(v >> 32);
	b[5] = (uint8_t)(v >> 40);
	b[6] = (uint8_t)(v >> 48);
	b[7] = (uint8_t)(v >> 56);
	memcpy(buffer, b, 8);
}

static inline uint8_t __yang_read_u8(const char * buffer)
{
	uint8_t v;
	memcpy(&v, buffer, 1);
	return v;
}

static inline uint16_t __yang_read_le16(const char * buffer)
{
	uint8_t b[2];
	memcpy(b, buffer, 2);
	return (uint16_t)b[0] | ((uint16_t)b[1] << 8);
}

static inline uint32_t __yang_read_le32(const char * buffer)
{
	uint8_t b[4];
	memcpy(b, buffer, 4);
	return (uint32_t)b[0]
		| ((uint32_t)b[1] << 8)
		| ((uint32_t)b[2] << 16)
		| ((uint32_t)b[3] << 24);
}

static inline uint64_t __yang_read_le64(const char * buffer)
{
	uint8_t b[8];
	memcpy(b, buffer, 8);
	return (uint64_t)b[0]
		| ((uint64_t)b[1] << 8)
		| ((uint64_t)b[2] << 16)
		| ((uint64_t)b[3] << 24)
		| ((uint64_t)b[4] << 32)
		| ((uint64_t)b[5] << 40)
		| ((uint64_t)b[6] << 48)
		| ((uint64_t)b[7] << 56);
}

static inline int8_t __yang_read_i8(const char * buffer)
{
	int8_t v;
	memcpy(&v, buffer, 1);
	return v;
}

static inline int16_t __yang_read_le_i16(const char * buffer)
{
	uint16_t u = __yang_read_le16(buffer);
	int16_t v;
	memcpy(&v, &u, 2);
	return v;
}

static inline int32_t __yang_read_le_i32(const char * buffer)
{
	uint32_t u = __yang_read_le32(buffer);
	int32_t v;
	memcpy(&v, &u, 4);
	return v;
}

static inline int64_t __yang_read_le_i64(const char * buffer)
{
	uint64_t u = __yang_read_le64(buffer);
	int64_t v;
	memcpy(&v, &u, 8);
	return v;
}

static inline float __yang_read_le_f32(const char * buffer)
{
	uint32_t u = __yang_read_le32(buffer);
	float v;
	memcpy(&v, &u, 4);
	return v;
}

static inline double __yang_read_le_f64(const char * buffer)
{
	uint64_t u = __yang_read_le64(buffer);
	double v;
	memcpy(&v, &u, 8);
	return v;
}

template <typename T>
static inline ProtoDataType __type_id(const T & t)
{
	(void)t;
	return (ProtoDataType)-1;
}

template <>
inline ProtoDataType __type_id(const int8_t & t)
{
	(void)t;
	return PDT_int8;
}

template <>
inline ProtoDataType __type_id(const uint8_t & t)
{
	(void)t;
	return PDT_uint8;
}

template <>
inline ProtoDataType __type_id(const int16_t & t)
{
	(void)t;
	return PDT_int16;
}

template <>
inline ProtoDataType __type_id(const uint16_t & t)
{
	(void)t;
	return PDT_uint16;
}

template <>
inline ProtoDataType __type_id(const int32_t & t)
{
	(void)t;
	return PDT_int32;
}

template <>
inline ProtoDataType __type_id(const uint32_t & t)
{
	(void)t;
	return PDT_uint32;
}

template <>
inline ProtoDataType __type_id(const int64_t & t)
{
	(void)t;
	return PDT_int64;
}

template <>
inline ProtoDataType __type_id(const uint64_t & t)
{
	(void)t;
	return PDT_uint64;
}

template <>
inline ProtoDataType __type_id(const float & t)
{
	(void)t;
	return PDT_float;
}

template <>
inline ProtoDataType __type_id(const double & t)
{
	(void)t;
	return PDT_double;
}

template <typename T>
static inline void __marshal_value(char * buffer, const T & t)
{
	(void)buffer;
	(void)t;
}

template <>
inline void __marshal_value(char * buffer, const int8_t & t)
{
	memcpy(buffer, &t, 1);
}

template <>
inline void __marshal_value(char * buffer, const uint8_t & t)
{
	memcpy(buffer, &t, 1);
}

template <>
inline void __marshal_value(char * buffer, const int16_t & t)
{
	uint16_t u;
	memcpy(&u, &t, 2);
	__yang_write_le16(buffer, u);
}

template <>
inline void __marshal_value(char * buffer, const uint16_t & t)
{
	__yang_write_le16(buffer, t);
}

template <>
inline void __marshal_value(char * buffer, const int32_t & t)
{
	uint32_t u;
	memcpy(&u, &t, 4);
	__yang_write_le32(buffer, u);
}

template <>
inline void __marshal_value(char * buffer, const uint32_t & t)
{
	__yang_write_le32(buffer, t);
}

template <>
inline void __marshal_value(char * buffer, const int64_t & t)
{
	uint64_t u;
	memcpy(&u, &t, 8);
	__yang_write_le64(buffer, u);
}

template <>
inline void __marshal_value(char * buffer, const uint64_t & t)
{
	__yang_write_le64(buffer, t);
}

template <>
inline void __marshal_value(char * buffer, const float & t)
{
	uint32_t u;
	memcpy(&u, &t, 4);
	__yang_write_le32(buffer, u);
}

template <>
inline void __marshal_value(char * buffer, const double & t)
{
	uint64_t u;
	memcpy(&u, &t, 8);
	__yang_write_le64(buffer, u);
}

#define MARSHAL_TAG(tag, type) \
	if (size < (int32_t)sizeof(uint16_t)) \
	{ \
		return -1; \
	} \
	__yang_write_u8(buffer, (uint8_t)(tag)); \
	__yang_write_u8(buffer + 1, (uint8_t)(type)); \
	buffer += (int32_t)sizeof(uint16_t); \
	ret += (int32_t)sizeof(uint16_t); \
	size -= (int32_t)sizeof(uint16_t);

#define MARSHAL_LEN(len) \
	if ((len) < 0 || (uint32_t)(len) > YANG_MAX_PAYLOAD) \
	{ \
		return -1; \
	} \
	if (size < (int32_t)sizeof(uint16_t)) \
	{ \
		return -1; \
	} \
	__yang_write_le16(buffer, (uint16_t)(len)); \
	buffer += (int32_t)sizeof(uint16_t); \
	ret += (int32_t)sizeof(uint16_t); \
	size -= (int32_t)sizeof(uint16_t);

#define MARSHAL_STRING(tag, str, maxlen) \
	{ \
		if ((maxlen) <= 0) \
		{ \
			return -1; \
		} \
		MARSHAL_TAG(tag, PDT_String); \
		(str)[(maxlen) - 1] = 0; \
		int32_t len = (int32_t)strlen(str); \
		MARSHAL_LEN(len); \
		if (size < len) \
		{ \
			return -1; \
		} \
		memcpy(buffer, str, (size_t)len); \
		buffer += len; \
		ret += len; \
		size -= len; \
	}

#define MARSHAL_NORMAL(tag, data) \
	{ \
		int type = __type_id(data); \
		assert(type >= PDT_int8 && type <= PDT_double); \
		MARSHAL_TAG(tag, type); \
		if (size < (int32_t)sizeof(data)) \
		{ \
			return -1; \
		} \
		__marshal_value(buffer, data); \
		buffer += (int32_t)sizeof(data); \
		ret += (int32_t)sizeof(data); \
		size -= (int32_t)sizeof(data); \
	}

#define MARSHAL_STRUCT(tag, s) \
	{ \
		MARSHAL_TAG(tag, PDT_Struct); \
		char * oldbuffer = buffer; \
		int32_t len = 0; \
		MARSHAL_LEN(len); \
		len = (s).Marshal(buffer, size); \
		if (len < 0 || (uint32_t)len > YANG_MAX_PAYLOAD) \
		{ \
			return -1; \
		} \
		__yang_write_le16(oldbuffer, (uint16_t)len); \
		buffer += len; \
		ret += len; \
		size -= len; \
	}

#define UNMARSHAL_TAG(type) \
	if (size < (int32_t)sizeof(uint16_t)) \
	{ \
		return -1; \
	} \
	type = __yang_read_u8(buffer + 1); \
	buffer += (int32_t)sizeof(uint16_t); \
	size -= (int32_t)sizeof(uint16_t);

#define UNMARSHAL_LEN(len) \
	if (size < (int32_t)sizeof(uint16_t)) \
	{ \
		return -1; \
	} \
	len = (int)__yang_read_le16(buffer); \
	buffer += (int32_t)sizeof(uint16_t); \
	size -= (int32_t)sizeof(uint16_t);

#define EXPECT_TAG(tag) (size > 0 && __yang_read_u8(buffer) == (uint8_t)(tag))

#define SKIP_DATA(type) \
	switch (type) \
	{ \
	case PDT_int8: \
	case PDT_uint8: \
		if (size < (int32_t)sizeof(int8_t)) \
		{ \
			return -1; \
		} \
		buffer += (int32_t)sizeof(int8_t); \
		size -= (int32_t)sizeof(int8_t); \
		break; \
	case PDT_int16: \
	case PDT_uint16: \
		if (size < (int32_t)sizeof(int16_t)) \
		{ \
			return -1; \
		} \
		buffer += (int32_t)sizeof(int16_t); \
		size -= (int32_t)sizeof(int16_t); \
		break; \
	case PDT_int32: \
	case PDT_uint32: \
	case PDT_float: \
		if (size < (int32_t)sizeof(int32_t)) \
		{ \
			return -1; \
		} \
		buffer += (int32_t)sizeof(int32_t); \
		size -= (int32_t)sizeof(int32_t); \
		break; \
	case PDT_int64: \
	case PDT_uint64: \
	case PDT_double: \
		if (size < (int32_t)sizeof(int64_t)) \
		{ \
			return -1; \
		} \
		buffer += (int32_t)sizeof(int64_t); \
		size -= (int32_t)sizeof(int64_t); \
		break; \
	case PDT_String: \
	case PDT_Struct: \
		{ \
			int len = 0; \
			UNMARSHAL_LEN(len); \
			if (size < len) \
			{ \
				return -1; \
			} \
			buffer += len; \
			size -= len; \
		} \
		break; \
	default: \
		return -1; \
	}

#define UNMARSHAL_STRING(tag, str, maxlen) \
	ok = false; \
	if (EXPECT_TAG(tag)) \
	{ \
		int type = 0; \
		UNMARSHAL_TAG(type); \
		if (type == PDT_String) \
		{ \
			int len = 0; \
			UNMARSHAL_LEN(len); \
			if (size < len) \
			{ \
				return -1; \
			} \
			if ((maxlen) > 0) \
			{ \
				int copy = len; \
				if (copy >= (maxlen)) \
				{ \
					copy = (maxlen) - 1; \
				} \
				if (copy > 0) \
				{ \
					memcpy(str, buffer, (size_t)copy); \
				} \
				(str)[copy] = 0; \
			} \
			buffer += len; \
			size -= len; \
			ok = true; \
		} \
		else \
		{ \
			SKIP_DATA(type); \
		} \
	}

#define UNMARSHAL_NORMAL(tag, data) \
	ok = false; \
	if (EXPECT_TAG(tag)) \
	{ \
		int type = 0; \
		UNMARSHAL_TAG(type); \
		switch (type) \
		{ \
		case PDT_int8: \
			if (size < (int32_t)sizeof(int8_t)) \
			{ \
				return -1; \
			} \
			data = __yang_read_i8(buffer); \
			ok = true; \
			break; \
		case PDT_uint8: \
			if (size < (int32_t)sizeof(uint8_t)) \
			{ \
				return -1; \
			} \
			data = __yang_read_u8(buffer); \
			ok = true; \
			break; \
		case PDT_int16: \
			if (size < (int32_t)sizeof(int16_t)) \
			{ \
				return -1; \
			} \
			data = __yang_read_le_i16(buffer); \
			ok = true; \
			break; \
		case PDT_uint16: \
			if (size < (int32_t)sizeof(uint16_t)) \
			{ \
				return -1; \
			} \
			data = __yang_read_le16(buffer); \
			ok = true; \
			break; \
		case PDT_int32: \
			if (size < (int32_t)sizeof(int32_t)) \
			{ \
				return -1; \
			} \
			data = __yang_read_le_i32(buffer); \
			ok = true; \
			break; \
		case PDT_uint32: \
			if (size < (int32_t)sizeof(uint32_t)) \
			{ \
				return -1; \
			} \
			data = __yang_read_le32(buffer); \
			ok = true; \
			break; \
		case PDT_int64: \
			if (size < (int32_t)sizeof(int64_t)) \
			{ \
				return -1; \
			} \
			data = __yang_read_le_i64(buffer); \
			ok = true; \
			break; \
		case PDT_uint64: \
			if (size < (int32_t)sizeof(uint64_t)) \
			{ \
				return -1; \
			} \
			data = __yang_read_le64(buffer); \
			ok = true; \
			break; \
		case PDT_float: \
			if (size < (int32_t)sizeof(float)) \
			{ \
				return -1; \
			} \
			data = __yang_read_le_f32(buffer); \
			ok = true; \
			break; \
		case PDT_double: \
			if (size < (int32_t)sizeof(double)) \
			{ \
				return -1; \
			} \
			data = __yang_read_le_f64(buffer); \
			ok = true; \
			break; \
		case PDT_String: \
		case PDT_Struct: \
			break; \
		default: \
			return -1; \
		}; \
		SKIP_DATA(type); \
	}

#define UNMARSHAL_STRUCT(tag, s) \
	ok = false; \
	if (EXPECT_TAG(tag)) \
	{ \
		int type = 0; \
		UNMARSHAL_TAG(type); \
		if (type == PDT_Struct) \
		{ \
			int len = 0; \
			UNMARSHAL_LEN(len); \
			if (size < len) \
			{ \
				return -1; \
			} \
			if ((s).Unmarshal(buffer, len) != 0) \
			{ \
				return -1; \
			} \
			ok = true; \
			buffer += len; \
			size -= len; \
		} \
		else \
		{ \
			SKIP_DATA(type); \
		} \
	}

