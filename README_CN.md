# libyang

[<img src="https://img.shields.io/github/license/esrrhs/libyang">](https://github.com/esrrhs/libyang)
[<img src="https://img.shields.io/github/languages/top/esrrhs/libyang">](https://github.com/esrrhs/libyang)
[<img src="https://img.shields.io/github/v/release/esrrhs/libyang">](https://github.com/esrrhs/libyang/releases)
[<img src="https://img.shields.io/github/downloads/esrrhs/libyang/total">](https://github.com/esrrhs/libyang/releases)
[<img src="https://img.shields.io/github/actions/workflow/status/esrrhs/libyang/go.yml?branch=master">](https://github.com/esrrhs/libyang/actions)

> **轻量消息代码生成工具——面向 C++ 的简单粗暴版 protobuf。**

[English](README.md) | [中文说明](README_CN.md)

---

## 简介

**libyang** 读取 XML 消息定义，生成带 `Marshal` / `Unmarshal` 的 C++ 结构体。字段通过 `tag` 做版本前后兼容：解码时跳过未知 tag，缺失字段保持当前值（若要回到默认值，请先调用 `Clear()`）。

生成器是纯 Go 命令行工具，不再依赖 Windows 下的 fakescript/`yang.exe`。生成代码只依赖随仓库提供的 [`yang.h`](yang.h)。

## 安装

从 **[Releases](https://github.com/esrrhs/libyang/releases)** 下载预编译二进制，或自行编译：

```bash
git clone https://github.com/esrrhs/libyang.git
cd libyang
go build -ldflags="-s -w" -o libyang .
```

Docker：

```bash
docker pull esrrhs/libyang
```

## 使用

1. 编辑 [`sample.xml`](sample.xml)（或自定义 schema）定义枚举与结构体。
2. 生成头文件：

```bash
./libyang -xml sample.xml -out sample.h
# 或
./libyang sample.xml sample.h
# 或
./run.sh
```

3. 在 C++ 工程中同时包含 `yang.h` 与生成的头文件。

查看版本：

```bash
./libyang -version
```

### Schema 示例

```xml
<result>
  <enum name="ConstDefine" comment="常量">
    <member name="ACC_LEN" type="32" comment="用户名长度"/>
    <member name="PWD_LEN" type="32" comment="密码长度"/>
  </enum>
  <enum name="MsgID" comment="消息 id">
    <member name="CS_REQ_LOGIN" type="1" comment="请求登录"/>
  </enum>
  <struct name="CSReqLogin" comment="请求登录">
    <member name="Acc" type="char" length="ACC_LEN" comment="用户名" tag="1"/>
    <member name="Pwd" type="char" length="PWD_LEN" comment="密码" tag="2"/>
  </struct>
</result>
```

支持的成员形态：

- 数值标量（`uint32_t`、`float` 等）与嵌套结构体
- 定长 `char` 字符串（`type="char"` + `length`）
- 带运行时计数的数组（`length` + `ref`）
- 标签联合体（`struct` 的 `type="union"`，成员用 `ref` 作为 case 枚举）

生成前会做 schema 校验。`tag` 必须在 1–255 且在同一结构体内唯一；`char` 字段需要正的 `length`（数字或已定义的枚举常量）；数组必须有 `ref`；类型与 union 的 case ref 必须已定义。

## 线格式

每个字段编码为：

```
tag: uint8
type: uint8   （yang.h 中的 ProtoDataType）
payload:
  整数:   小端序的有符号补码 / 无符号值
  float:  IEEE-754 binary32，按位以小端序存储
  double: IEEE-754 binary64，按位以小端序存储
  字符串: 小端 uint16 长度，后接 len 字节（线上不必带尾部 NUL）
  结构体: 小端 uint16 长度，后接 len 字节的嵌套字段
```

限制：

- tag 范围为 1–255。
- 字符串和嵌套结构体的载荷长度最多 65535 字节。若将超过该上限，`Marshal` 返回 `-1`，而不会截断长度后继续写出。

这是 0.2 为可移植性做的线格式演进。整数和长度现在始终使用小端序，并通过 `memcpy` 读写，因而未对齐缓冲区是安全的。小端序机器上的布局与旧的本机序编码一致；大端序机器不再按本机序写入，因此 0.2 之前在大端序机器上写出的记录并不兼容。

### 字段演进与错误语义

- 解码时跳过未知 tag（向前兼容）。
- 缺失字段保持原值（若先 `Clear()` 再解码，则相当于使用默认值，向后兼容）。
- 已知字段的载荷被截断或损坏时，`Unmarshal` 返回 `-1`。已知 tag 的类型不匹配会跳过该字段载荷，以免后续解析错位。
- union 必须有合法的判别字段（tag 1）以及对应分支载荷（tag 2）。失败时返回 `-1`，不会采用新的 `m_Type` 或 union 数据。
- `Marshal` 成功时返回写出的字节数；缓冲区不足或长度超过 65535 时返回 `-1`。
- `Unmarshal` 成功返回 0，失败返回 `-1`。失败后对象可能已被部分更新，请勿继续使用。

## 测试

```bash
go test -count=1 ./...
./run_cpp_tests.sh
```

若本机有 C++ 编译器，`go test` 也会跑 C++ 运行时测试。编译器支持时，C++ 测试会启用 ASan/UBSan。

## 打包发布

```bash
./pack.sh
```

跨平台压缩包输出到 `pack/`（含二进制、`yang.h`、`sample.xml` 与文档）。**Release** 流水线会监视 `version.go`：当其版本号在 `master` 上发生变更（且对应 tag 尚不存在）时，CI 会执行 `./pack.sh` 并发布 GitHub Release。

版本历史见 [CHANGELOG.md](CHANGELOG.md)。

## 许可

MIT — 见 [LICENSE](LICENSE)。
