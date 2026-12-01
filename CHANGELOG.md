# Changelog

## 0.2

- Fix `int8_t` Marshal in debug builds (`PDT_int8` is 0; the type assertion no longer rejects it).
- Terminate decoded strings at the actual length so reused objects do not keep leftover characters.
- Skip the payload when a struct field's wire type does not match, so later fields stay aligned.
- Reject Marshal of string or nested-struct payloads larger than 65535 instead of truncating the length.
- Propagate nested and union decode failures instead of returning success with stale union state.
- Validate schemas before generation (tag range, duplicate names/tags, lengths, refs, types, union cases). Symbolic constant lengths remain supported.
- Encode integers and lengths as explicit little-endian and read/write with `memcpy`, so unaligned buffers are safe. On little-endian machines the layout matches the previous native encoding; big-endian machines no longer write values in native byte order.
- Add compiled C++ runtime tests (ASan/UBSan when available) and merge the duplicate Go test workflows.
- Document the wire format and error semantics. Include `README_CN.md` in release packages. Make the README schema example self-contained.

## 0.1

- Rewrite the generator in Go and modernize packaging and CI.
