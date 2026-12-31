# yypack 宏使用指南

> 适用版本：yytools（2026-12-31，含 TOML 族与成员注册表派生宏）
> 相关头文件：`yy/yypack_json.h`、`yy/yypack_xml.h`、`yy/yypack_toml.h`、`yy/yypack_member.h`、`yy/yypack_text.h`、`yy/yypack_print.h`、`yy/yypack_buffer.h`、`yy/yypack_stream.h`、`yy/yypack_struct_str.h`、`yy/yypack_data_stream.h`

---

## 一、为什么要按用途分族

重构前，yytools 的结构体序列化只有一个入口：`YY_PACK_REFLECT` 声明反射成员，`YY_PACK_JSON` 复用这份反射做 JSON 编解码。这样的设计有两个问题：

1. **修饰语义被迫耦合**。JSON 需要「必填」「别名」「继承」「位域」「空值省略」这一整套修饰，这些修饰对二进制序列化、文本打印毫无意义，却因为共用一份成员列表而被迫出现在同一个宏里。
2. **一份成员列表撑不住多种用途**。同一个结构体在「日志打印」和「网络协议」里想要的字段顺序、字段形态常常不同；想让某一族做特殊处理，就必须绕开宏、去手写适配代码。

重构后的做法是**按用途分族**：

- 每个**用途**一个宏（JSON / TEXT / PRINT / BUFFER / STREAM）；
- 每个宏**对结构体定义一次**，即满足该用途的全部需求（普通成员 + 成员级自定义处理），不需要先声明反射；
- 各族的**元数据容器彼此独立**（`TextFields<T>` / `PrintFields<T>` / `BufferFields<T>` / `StreamFields<T>`），所以一族的修饰**不会外溢**到另一族。

**各族自治、JSON 的 FLAG 独享**是这次重构的核心约定：

> JSON 族的分组语法（`O` / `X(F(...))` / `M` / `A` / `AF` / `I` / `B` / `C` / `E`）以及 FLAG（`OE` / `EN` / `M` / `SL`）**只在 JSON 族内有效**。
> TEXT / PRINT / BUFFER / STREAM 四族各有**两个二选一**的宏：基础宏（裸成员列表）与 MEMBER 宏（`O(...)` / `C(...)` 分组）。
> 在非 JSON 族里写 `X(F(OE), name)` 或 `M(id)`，会直接**编译报错**（分组名未定义），而不是被静默忽略。

这样做的收益是：每族的语义边界清晰、编译期即可发现误用；同一个类型需要多种用途时，可用 `YY_PACK_MEMBERS` 登记一份成员列表，再用各族 `_X` 派生宏复用（见 [十五、成员注册表](#十五成员注册表yy_pack_members-与派生宏)）；需要成员级修饰时仍在对应族写完整宏（见 [七、组合使用](#七组合使用)）。

**没有一次性声明所有能力的复合宏**（不存在 `YY_PACK_ALL` 之类）；`YY_PACK_MEMBERS` 只登记普通成员，各族的 `_X` 派生宏按需分别调用。

---

## 二、宏族总览

| 族 | 基础宏 | MEMBER 宏 | 头文件 | 用途 | 分组语法 | API |
| --- | --- | --- | --- | --- | --- | --- |
| JSON | `YY_PACK_JSON` | — | `yy/yypack_json.h` | JSON 编解码 | `O(...)` / `X(F(...),...)` / `M(...)` / `A(...)` / `AF(...)` / `I(...)` / `B(...)` / `C(...)` / `E(...)` | `yypack::json_pack::encode` / `decode` / `decode_file` / `decode_default` |
| XML | 共用 `YY_PACK_JSON` | — | `yy/yypack_xml.h` | XML 编解码（与 JSON 共用声明） | 同 JSON + XML 专属 FLAG/别名（`ATTR` / `XML_CONTENT`、`xml:vl@elem` / `sbs` / `cdata`） | `yypack::xml_pack::encode(val, root)` / `decode` / `decode_file` |
| TOML | `YY_PACK_TOML` | — | `yy/yypack_toml.h` | TOML 编解码 | 同 JSON（`O` / `X(F(...))` / `M` / `A` / `AF` / `I` / `B` / `C` / `E`） | `yypack::toml_pack::encode` / `decode` / `decode_file` / `decode_default` |
| 成员注册表 | `YY_PACK_MEMBERS` | — | `yy/yypack_member.h` | 登记普通成员，供各族 `_X` 派生复用 | 裸成员列表 | `YY_PACK_TEXT_X` / `YY_PACK_PRINT_X` / `YY_PACK_JSON_X` / `YY_PACK_TOML_X` / `YY_PACK_STRUCT_STR_X` / `YY_PACK_BUFFER_X` / `YY_PACK_STREAM_X` |
| TEXT | `YY_PACK_TEXT` | `YY_PACK_TEXT_MEMBER` | `yy/yypack_text.h` | 结构体 → 字符串（可读值 / 代码声明） | 裸成员 / `O(...)` + `C(func, member)` | `yy::text::toString` / `yy::text::toDeclaration` |
| PRINT | `YY_PACK_PRINT` | `YY_PACK_PRINT_MEMBER` | `yy/yypack_print.h` | 重载 `operator<<`，直接 `std::cout << obj` | 裸成员 / `O(...)` + `C(func, member)` | `std::cout << obj` |
| BUFFER | `YY_PACK_BUFFER` | `YY_PACK_BUFFER_MEMBER` | `yy/yypack_buffer.h` | 指定内存区二进制读写 | 裸成员 / `O(...)` + `C(encFunc, decFunc, member)` | `yy::buffer::write` / `read`；`yy::BufferWriter` / `yy::BufferReader` |
| STREAM | `YY_PACK_STREAM` | `YY_PACK_STREAM_MEMBER` | `yy/yypack_stream.h` | 流式二进制序列化（可落文件） | 裸成员 / `O(...)` + `C(encFunc, decFunc, member)` | `yy::DataStream` 的 `<<` / `>>`、`writeHeader` / `readHeader`、`saveToFile` / `loadFromFile` |

### 2.1 基础宏与 MEMBER 宏的关系

非 JSON 族每族提供**两个二选一**的宏，生成的是**完全相同**的 traits：

```cpp
// 基础宏：全部成员都是常规成员，直接裸写成员名
YY_PACK_PRINT( DeviceConfig, id, name, channels );

// MEMBER 宏：需要成员级自定义时使用，必须列全全部成员
YY_PACK_PRINT_MEMBER( DeviceConfig,
                      C( fmtPrice, price ),   // 定制的成员写 C 组
                      O( id, name, channels ) );  // 其余成员写 O 组
```

要点：

- **同一个类型只能选其中一个**。两个宏都生成 `PrintFields<T>` 与 `is_yypack_print<T>` 的显式特化，同时使用会因特化重复而编译报错；
- 基础宏是**单层展开**（成员逐个展开），不会暴露内部宏名；
- MEMBER 宏是**两层展开**（先展分组列表，再展组内成员），`O(...)` 组内可以列多个成员；
- **MEMBER 宏必须列全该类型的全部成员**（定制的写 `C` 组，其余写 `O` 组），漏写的成员不会被处理；
- 两者语义完全等价，成员上限都是 30。

分组语法的含义（MEMBER 宏专用）：

| 分组 | 适用族 | 含义 | 函数签名 |
| --- | --- | --- | --- |
| `O( m1, m2, ... )` | 全部 | 普通成员，按该族的默认规则处理 | — |
| `C( func, member )` | TEXT / PRINT | 成员自定义格式化 | `std::string func( const MemberType& value, const char* fieldName )` |
| `C( encFunc, decFunc, member )` | BUFFER / STREAM | 成员自定义二进制编解码 | `bool enc( yy::DataStream& s, const MemberType& value, const char* fieldName )`<br>`bool dec( yy::DataStream& s, MemberType& value, const char* fieldName )` |

> JSON 族的 `O(...)` 是 xpack 原生写法，保持不变，与非 JSON 族的裸成员列表不是同一回事。

---

## 三、TEXT 族：`YY_PACK_TEXT`

### 3.1 语法说明

结构体 → 字符串，两种输出形态：

- **`yy::text::toString( obj, name )`** —— 可读值形态：多行、带类型名、变量名、字段名，适合日志与调试；
- **`yy::text::toDeclaration( obj, name )`** —— 代码声明形态：`字段名 = 值;` 的形式，供代码生成器消费。

`name` 可省略；省略后不打印变量名。基础宏里的成员按默认规则转字符串（字符串带引号、浮点固定 4 位小数、容器展开为 `{ ... }`）。需要成员级自定义时改用 `YY_PACK_TEXT_MEMBER`，用 `C( func, member )` 让单个成员走自定义格式化。

### 3.2 完整示例

```cpp
#include <iostream>
#include <string>
#include <vector>
#include "yy/yypack_text.h"

struct DeviceConfig
{
    int              id;
    std::string      name;
    std::vector<int> channels;
};
YY_PACK_TEXT( DeviceConfig, id, name, channels );

int main()
{
    DeviceConfig cfg { 7, "cam0", { 1, 2, 3 } };

    // 形态 A：可读值（多行，带字段名）
    std::string txt = yy::text::toString( cfg, "cfg" );
    std::cout << "[toString]\n" << txt << "\n";

    // 形态 B：代码声明（字段名 = 值，供代码生成器消费）
    std::string decl = yy::text::toDeclaration( cfg, "cfg" );
    std::cout << "[toDeclaration]\n" << decl << "\n";
    return 0;
}
```

### 3.3 输出示例

```
[toString]
DeviceConfig cfg = {
    .id = 7,
    .name = "cam0",
    .channels = { 1, 2, 3 },
}
[toDeclaration]
DeviceConfig cfg
{
    id = 7;
    name = "cam0";
    channels = {1,2,3};
};
```

### 3.4 成员自定义格式化

`C( func, member )` 的函数签名为 `std::string func( const MemberType& value, const char* fieldName )`。`fieldName` 由宏传入，方便同一个函数服务于多个成员。

```cpp
#include <cstdio>
#include <iostream>
#include <string>
#include "yy/yypack_text.h"

std::string formatMoney( const double& value, const char* fieldName )
{
    char buf[ 64 ];
    std::snprintf( buf, sizeof( buf ), "%.2f CNY", value );
    (void)fieldName;
    return buf;
}

struct Order
{
    int    id;
    double price;
    bool   paid;
};
YY_PACK_TEXT_MEMBER( Order,
                     O(id),
                     C( formatMoney, price ),   // 只有 price 特殊处理
                     O(paid) );

int main()
{
    Order order { 42, 12.5, true };
    std::cout << yy::text::toString( order, "order" ) << std::endl;
    return 0;
}
```

输出：

```
Order order = {
    .id = 42,
    .price = 12.50 CNY,
    .paid = 1,
}
```

> TEXT 族没有「必填」「别名」这些概念，`C` 只接受「函数 + 成员」两个参数，没有 `F(...)`，也没有 `M` / `A` / `I` / `B`。

---

## 四、PRINT 族：`YY_PACK_PRINT`

### 4.1 语法说明

重载 `operator<<`，让 `std::cout << obj` 直接打印结构体，输出**单行紧凑**形态，适合日志。

- MEMBER 宏的分组语法与 TEXT 族完全一致：`O(...)` / `C(func, member)`；
- `C` 的函数签名与 TEXT 族相同，但两族的 `C` **互相独立** —— 想让两个族输出不同形态，就写两个不同的格式化函数；
- 生成的 `operator<<` 位于**调用宏时所处的命名空间**。全局结构体就在全局命名空间；第三方结构体同样适用 —— 在能看见该类型的命名空间里写一次宏即可，不修改其定义。
- 成员声明有两个二选一的宏：`YY_PACK_PRINT( T, id, name )`（基础宏，裸成员）与 `YY_PACK_PRINT_MEMBER( T, C( func, m ), O( m ) )`（MEMBER 宏，需列全全部成员）。

### 4.2 完整示例

```cpp
#include <iostream>
#include <string>
#include <vector>
#include "yy/yypack_print.h"

struct DeviceConfig
{
    int              id;
    std::string      name;
    std::vector<int> channels;
};
YY_PACK_PRINT( DeviceConfig, id, name, channels );

int main()
{
    DeviceConfig cfg { 7, "cam0", { 1, 2, 3 } };
    std::cout << cfg << std::endl;
    return 0;
}
```

### 4.3 输出示例

```
DeviceConfig{id=7,name="cam0",channels={1,2,3}}
```

### 4.4 成员自定义格式化

```cpp
#include <iostream>
#include <string>
#include "yy/yypack_print.h"

std::string formatMoneyCompact( const double& value, const char* fieldName )
{
    (void)fieldName;
    return std::to_string( static_cast<long long>( value ) ) + "CNY";
}

struct Order
{
    int    id;
    double price;
    bool   paid;
};
YY_PACK_PRINT_MEMBER( Order, O(id), C( formatMoneyCompact, price ), O(paid) );

int main()
{
    Order order { 42, 12.0, true };
    std::cout << order << std::endl;
    return 0;
}
```

输出：

```
Order{id=42,price=12CNY,paid=1}
```

---

## 五、BUFFER 族：`YY_PACK_BUFFER`

### 5.1 语法说明

在**调用方提供的内存区**内直接写入 / 解析二进制数据，不做中间拷贝。

- 自由函数式：`yy::buffer::write( obj, mem, capacity, &used )` 写入、`yy::buffer::read( obj, mem, length, &consumed )` 读取，两者都返回 `bool`；
- 面向对象式：`yy::BufferWriter w( mem, cap ); w << obj;` 与 `yy::BufferReader r( mem, len ); r >> obj;`，通过 `w.ok()` / `w.written()` / `w.errorString()` 与 `r.ok()` / `r.consumed()` / `r.errorString()` 取状态；
- 写入严格受容量约束，越界即失败，**不会写坏内存区**；读取时按剩余长度判定，截断或非法数据返回 `false`；
- 容器元素个数受 `DataStream::setMaxElementCount` 上限保护，防恶意包导致巨量分配。

成员声明有两个二选一的宏：`YY_PACK_BUFFER( T, id, name )`（基础宏，裸成员）与 `YY_PACK_BUFFER_MEMBER( T, C( enc, dec, m ), O( m ) )`（MEMBER 宏，需列全全部成员）。

### 5.2 完整示例

```cpp
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>
#include "yy/yypack_buffer.h"

struct DeviceConfig
{
    int              id;
    std::string      name;
    std::vector<int> channels;
};
YY_PACK_BUFFER( DeviceConfig, id, name, channels );

int main()
{
    DeviceConfig cfg { 7, "cam0", { 1, 2, 3 } };

    uint8_t mem[ 64 ];
    size_t  used = 0;
    bool    ok = yy::buffer::write( cfg, mem, sizeof( mem ), &used );
    std::cout << "write ok=" << ok << " used=" << used << "\n";

    DeviceConfig back {};
    size_t      pos = 0;
    bool ok2 = yy::buffer::read( back, mem, used, &pos );
    std::cout << "read ok=" << ok2 << " consumed=" << pos << "\n";
    return 0;
}
```

输出：

```
write ok=1 used=28
read ok=1 consumed=28
```

### 5.3 容量不足的处理

写入严格受容量约束。容量不足时 `yy::buffer::write` 返回 `false`（**不写坏内存区**，也不会返回已写入的字节数）。需要错误描述时用面向对象写法：

```cpp
#include <cstdint>
#include <iostream>
#include "yy/yypack_buffer.h"

struct DeviceConfig
{
    int id;
};
YY_PACK_BUFFER( DeviceConfig, id );

int main()
{
    DeviceConfig cfg { 7 };

    uint8_t tiny[ 2 ];               // 故意给一个不够大的缓冲区
    yy::BufferWriter w( tiny, sizeof( tiny ) );
    w << cfg;
    std::cout << "ok=" << w.ok() << " err=" << w.errorString() << std::endl;
    return 0;
}
```

输出：

```
ok=0 err=data stream: external buffer overflow
```

---

## 六、STREAM 族：`YY_PACK_STREAM`

### 6.1 语法说明

基于 `yy::DataStream` 的流式二进制序列化，适合连续写多个对象、落文件、跨进程传输。

- `yy::DataStream ds; ds.writeHeader(); ds << obj;` 写入；`yy::DataStream in; in.readHeader(); in >> obj;` 读取；
- `ds.saveToFile( path )` 把已写入的数据落盘；`in.loadFromFile( path )` 载入并切到读模式；
- 流头布局：`magic "YYDS"(4) + version(uint16) + byteOrder(uint8)`。`readHeader()` 会以流头中的字节序覆盖当前设置；
- 字节序由 `setByteOrder( yy::ByteOrder::BigEndian / LittleEndian )` 指定，版本号由 `setVersion( ver )` 指定（需配合 `writeHeader()` 落盘）。

成员声明有两个二选一的宏：`YY_PACK_STREAM( T, id, name )`（基础宏，裸成员）与 `YY_PACK_STREAM_MEMBER( T, C( enc, dec, m ), O( m ) )`（MEMBER 宏，需列全全部成员）。

### 6.2 完整示例

```cpp
#include <iostream>
#include <string>
#include <vector>
#include "yy/yypack_stream.h"

struct DeviceConfig
{
    int              id;
    std::string      name;
    std::vector<int> channels;
};
YY_PACK_STREAM( DeviceConfig, id, name, channels );

int main()
{
    DeviceConfig cfg { 7, "cam0", { 1, 2, 3 } };

    yy::DataStream ds;
    ds.setByteOrder( yy::ByteOrder::BigEndian );
    ds.setVersion( 1 );
    ds.writeHeader();
    ds << cfg << cfg;                      // 连续写入多个对象
    bool saved = ds.saveToFile( "cfg.bin" );
    std::cout << "saved=" << saved << " size=" << ds.size() << "\n";

    yy::DataStream in;
    bool          loaded = in.loadFromFile( "cfg.bin" );
    in.readHeader();
    DeviceConfig back {};
    in >> back;
    std::cout << "loaded=" << loaded << " name=" << back.name << "\n";
    return 0;
}
```

输出：

```
saved=1 size=63
loaded=1 name=cam0
```

---

## 七、组合使用

### 7.1 同一类型同时声明两个二进制族

**同一类型可以同时声明 BUFFER 与 STREAM 两族**，两族元数据完全独立，**成员顺序可以不同**，各自往返都正确：

```cpp
#include <iostream>
#include <string>
#include <vector>
#include "yy/yypack_buffer.h"
#include "yy/yypack_stream.h"

struct DeviceConfig
{
    int              id;
    std::string      name;
    std::vector<int> channels;
};
YY_PACK_BUFFER( DeviceConfig, id, name, channels );  // BUFFER 族顺序
YY_PACK_STREAM( DeviceConfig, channels, name, id );  // STREAM 族顺序

int main()
{
    DeviceConfig cfg { 7, "cam0", { 1, 2, 3 } };

    // BUFFER 路径：按 BUFFER 族顺序 (id, name, channels)
    uint8_t mem[ 64 ] = { 0 };
    size_t  used = 0;
    yy::buffer::write( cfg, mem, sizeof( mem ), &used );

    // STREAM 路径：按 STREAM 族顺序 (channels, name, id)
    yy::DataStream ds;
    ds.write( cfg );

    std::cout << "buffer used=" << used << " stream size=" << ds.size() << "\n";
    return 0;
}
```

输出（两族总字节数可能相同，但字节**内容**不同 —— 成员顺序不同）：

```
buffer used=28 stream size=28
```

此时：

- `yy::buffer::write` / `yy::buffer::read` **始终**按 `BufferFields<T>` 的成员顺序读写；
- `yy::DataStream` 的 `<<` / `>>` **始终**按 `StreamFields<T>` 的成员顺序读写；
- 两条路径写出的字节布局不同（成员顺序不同），但都能各自正确往返。

这一行为由 `yy::DataStream` 的**族上下文**（`DataStream::BinaryFamily` 枚举 + `setBinaryFamily()` / `binaryFamily()`）保证：`yy::BufferWriter` / `yy::BufferReader` 构造时把族上下文固定为 `BinaryFamily::Buffer`，`yy::DataStream` 的 `<<` / `>>` 默认使用 `BinaryFamily::Stream`。

**嵌套成员沿用外层的族上下文**：

- 在 BUFFER 路径上递归到的嵌套结构体，用该类型自己的 `BufferFields` 顺序；
- 在 STREAM 路径上递归到的嵌套结构体，用该类型自己的 `StreamFields` 顺序；
- 若某个嵌套类型只声明了一个族，则在该族上下文下回退使用它自己声明的那一族。

完整示例（两族成员顺序不同，往返均正确）：

```cpp
#include <cstdint>
#include <iostream>
#include <string>
#include "yy/yypack_buffer.h"
#include "yy/yypack_stream.h"

struct Inner
{
    int         x;
    std::string tag;
};
YY_PACK_BUFFER( Inner, x, tag );
YY_PACK_STREAM( Inner, tag, x );

struct Outer
{
    int   id;
    Inner inner;
};
YY_PACK_BUFFER( Outer, id, inner );
YY_PACK_STREAM( Outer, id, inner );

int main()
{
    Outer o { 7, Inner { 3, "t" } };

    // BUFFER 路径：内层按 BUFFER 族顺序 (x, tag)
    uint8_t mem[ 64 ] = { 0 };
    size_t  used = 0;
    yy::buffer::write( o, mem, sizeof( mem ), &used );
    Outer backBuffer {};
    yy::buffer::read( backBuffer, mem, used, nullptr );
    std::cout << "buffer id=" << backBuffer.id
              << " x=" << backBuffer.inner.x
              << " tag=" << backBuffer.inner.tag << "\n";

    // STREAM 路径：内层按 STREAM 族顺序 (tag, x)
    yy::DataStream ds;
    ds.write( o );
    yy::DataStream in( ds.dataPtr(), ds.size() );
    Outer backStream {};
    in.read( backStream );
    std::cout << "stream id=" << backStream.id
              << " x=" << backStream.inner.x
              << " tag=" << backStream.inner.tag << "\n";
    return 0;
}
```

输出：

```
buffer id=7 x=3 tag=t
stream id=7 x=3 tag=t
```

### 7.2 同一类型同时要 JSON 和二进制

**成员列表写两遍**，但**两遍的修饰语义各自纯粹** —— JSON 那遍的 `OE` / `SL` 不会泄漏到二进制族：

```cpp
#include <iostream>
#include <string>
#include <vector>
#include "yy/yypack_json.h"
#include "yy/yypack_stream.h"

struct DeviceConfig
{
    int              id;
    std::string      name;
    std::vector<int> channels;
};

// JSON 族：JSON 专属语义
YY_PACK_JSON( DeviceConfig,
              O(id),
              X(F(OE), name),
              X(F(SL), channels) );

// STREAM 族：二进制语义，不认识 F(OE)
YY_PACK_STREAM( DeviceConfig,
                id,
                name,
                channels );

int main()
{
    DeviceConfig cfg { 7, "cam0", { 1, 2, 3 } };
    std::cout << yypack::json_pack::encode( cfg ) << std::endl;
    return 0;
}
```

输出：

```
{"id":7,"name":"cam0","channels":[1,2,3]}
```

要点：

- **没有复合宏**。本期不提供「一次声明、多个族生效」的宏，每族各写一行；
- **各族元数据互不干扰**。一族的成员顺序、自定义处理都不会影响另一族；
- **若某成员在两族里都需要特殊处理，就两族各写各的 `C`**。TEXT 的格式化函数与 STREAM 的编解码函数本来也是两回事。

### 7.3 嵌套结构体

**嵌套的类型必须各自声明对应族的宏**，才会被正确递归处理：

```cpp
#include <iostream>
#include <string>
#include <vector>
#include "yy/yypack_text.h"

struct Point
{
    int x;
    int y;
};
struct CameraCfg
{
    int              id;
    Point            offset;
    std::string      name;
    std::vector<int> channels;
};

YY_PACK_TEXT( Point, x, y );          // 嵌套类型各自声明
YY_PACK_TEXT( CameraCfg, id, offset, name, channels );

int main()
{
    CameraCfg cfg { 1, { 2, 3 }, "cam0", { 1, 2, 3 } };
    std::cout << yy::text::toString( cfg, "cfg" ) << std::endl;
    return 0;
}
```

输出：

```
CameraCfg cfg = {
    .id = 1,
    .offset = {
        .x = 2,
        .y = 3,
    },
    .name = "cam0",
    .channels = { 1, 2, 3 },
}
```

各族的嵌套支持情况：

| 族 | 嵌套结构体 | C 数组 | STL 容器 |
| --- | --- | --- | --- |
| JSON | 递归编解码 | 数组 | vector / list / deque / set / map / pair / tuple / optional / variant |
| TEXT | 递归打印 | 递归打印 | 按值展开 |
| PRINT | 递归紧凑打印 | 递归打印 | 紧凑展开 |
| BUFFER / STREAM | 递归读写（沿用外层的族上下文） | uint32 长度前缀 + 逐元素 | uint32 长度前缀 |

### 7.4 多用途组合速查

| 需求 | 写法 | 成员列表写几次 |
| --- | --- | --- |
| 只要 JSON | `YY_PACK_JSON(T, O(id), O(name))` | 1 |
| 只要字符串 | `YY_PACK_TEXT(T, id, name)` | 1 |
| 只要 `std::cout` 打印 | `YY_PACK_PRINT(T, id, name)` | 1 |
| 只要内存区二进制 | `YY_PACK_BUFFER(T, id, name)` | 1 |
| 只要流式二进制 | `YY_PACK_STREAM(T, id, name)` | 1 |
| JSON + 二进制 | 两个宏各一份列表 | 2（各带本族修饰） |
| 内存区二进制 + 流式二进制 | 两个宏各一份列表（顺序可不同） | 2 |
| 第三方结构体 + JSON | `YY_PACK_JSON(timeval, O(tv_sec, tv_usec))` | 1 |

---

## 八、JSON 族：`YY_PACK_JSON`（既有）

### 8.1 语法说明

JSON 族是唯一拥有完整修饰语义的一族，它的分组**只在 JSON 族内有效**：

| 分组 | 含义 |
| --- | --- |
| `O( m1, m2, ... )` | 普通成员 |
| `X( F(FLAG), member )` | 带 FLAG 的成员，FLAG 可组合：`OE`（空值不输出）、`EN`（空值输出 null）、`M`（必填）、`SL`（pretty 输出时数组单行） |
| `M( member )` | 必填成员（等价于 `X(F(M), member)`） |
| `A( member, "别名描述" )` | 成员别名，描述格式 `"[def] [type:name[,flag,key@value]] ..."`，可按后端分别指定 |
| `AF( F(FLAG), member, "别名描述" )` | 别名 + FLAG |
| `I( Base1, Base2 )` | 继承基类成员（基类本身也需声明 `YY_PACK_JSON`） |
| `B( F(FLAG), bitfield )` | 位域成员 |
| `C( custom, F(FLAG), member )` | 成员自定义编解码（JSON 族语义），`custom` 是函数名前缀，需配套实现 `custom_encode` / `custom_decode` |
| `E( F(FLAG), member )` | 枚举成员（语法同 `X`，语义同 `O`） |

### 8.2 完整示例

```cpp
#include <iostream>
#include <string>
#include <vector>
#include "yy/yypack_json.h"

struct DeviceConfig
{
    int              id;
    std::string      name;
    std::vector<int> channels;
};
YY_PACK_JSON( DeviceConfig,
              O(id),
              X(F(OE), name),
              X(F(SL), channels) );

int main()
{
    DeviceConfig cfg { 7, "cam0", { 1, 2, 3 } };
    std::string  compact = yypack::json_pack::encode( cfg );
    std::cout << "[compact] " << compact << "\n";
    std::string  pretty  = yypack::json_pack::encode( cfg, 4, ' ' );
    std::cout << "[pretty]\n" << pretty << "\n";

    DeviceConfig out {};
    std::string  err;
    bool ok = yypack::json_pack::decode( compact, out, &err );
    std::cout << "decode ok=" << ok << " err=" << err << "\n";
    return 0;
}
```

输出：

```
[compact] {"id":7,"name":"cam0","channels":[1,2,3]}
[pretty]
{
    "id": 7,
    "name": "cam0",
    "channels": [1, 2, 3]
}
decode ok=1 err=
```

---

## 九、成员级自定义二进制编解码

BUFFER 族与 STREAM 族的 `C` 参数个数相同（**编解码函数 + 成员**），但两族的 `C` **互相独立**，各自的编解码函数要分别写。

编解码函数的底层流统一是 `yy::DataStream&`，签名形如：

```text
bool enc( yy::DataStream& s, const MemberType& value, const char* fieldName );
bool dec( yy::DataStream& s, MemberType& value, const char* fieldName );
```

紧凑 varint 编码完整示例：

```cpp
#include <cstdint>
#include <iostream>
#include "yy/yypack_buffer.h"

bool encodeVarint( yy::DataStream& s, const uint32_t& value, const char* fieldName )
{
    (void)fieldName;
    uint32_t v = value;
    do
    {
        uint8_t byte = static_cast<uint8_t>( v & 0x7FU );
        v >>= 7;
        if ( v != 0 )
        {
            byte = static_cast<uint8_t>( byte | 0x80U );
        }
        if ( !s.writeUInt8( byte ) )
        {
            return false;
        }
    } while ( v != 0 );
    return true;
}

bool decodeVarint( yy::DataStream& s, uint32_t& value, const char* fieldName )
{
    (void)fieldName;
    uint32_t result = 0;
    int      shift  = 0;
    uint8_t  byte   = 0;
    do
    {
        if ( !s.readUInt8( byte ) )
        {
            return false;
        }
        result |= static_cast<uint32_t>( byte & 0x7FU ) << shift;
        shift += 7;
        if ( shift > 35 )
        {
            return false;   // 非法长度
        }
    } while ( ( byte & 0x80U ) != 0 );
    value = result;
    return true;
}

struct Header
{
    uint32_t id;
    uint32_t size;
};
YY_PACK_BUFFER_MEMBER( Header,
                     C( encodeVarint, decodeVarint, id ),   // 只有 id 用 varint
                     O(size) );

int main()
{
    Header h { 300, 42 };

    uint8_t mem[ 32 ];
    size_t  used = 0;
    yy::buffer::write( h, mem, sizeof( mem ), &used );

    Header back {};
    yy::buffer::read( back, mem, used, nullptr );
    std::cout << "id=" << back.id << " size=" << back.size
              << " bytes=" << used << std::endl;
    return 0;
}
```

输出（`id` 用 varint 编码，300 只占 2 字节）：

```
id=300 size=42 bytes=6
```

> 注意：同一个成员**不要**同时出现在 `O(...)` 和 `C(...)` 里 —— 那会导致该成员被写两遍、读两遍，读写两端仍然自洽，但数据里会有重复字段，属于使用错误。

---

## 十、容器扩展宏：接入 Qt 等第三方容器

yytools 本身**不依赖 Qt**，也不引入任何第三方头文件。第三方容器（Qt 的 `QList` / `QMap` / `QString` / `QByteArray` 等）通过**四个扩展宏**接入序列化，宏只生成 trait 特化，不含任何 Qt 符号。

四个扩展宏（声明在 `yy/yypack_fields.h`）：

| 宏 | 语义 | 二进制格式 | 容器接口要求 |
| --- | --- | --- | --- |
| `YY_PACK_AS_SEQUENCE( TYPE )` | 序列容器 | uint32 元素数 + 逐元素 | `size()`、`begin()` / `end()`、`clear()`、`value_type`、追加接口 |
| `YY_PACK_AS_ASSOC( TYPE )` | 关联容器 | uint32 元素数 + 逐 kv 对（先键后值） | `size()`、`begin()` / `end()`、`clear()`、`key_type` / `mapped_type`、`insert(k, v)`、元素有 `.first` / `.second` |
| `YY_PACK_AS_TEXT( TYPE, TO_EXPR, FROM_EXPR )` | 文本容器 | uint32 字节长度 + 字节内容 | 由 `TO_EXPR` / `FROM_EXPR` 决定 |
| `YY_PACK_AS_BYTES( TYPE, TO_EXPR, FROM_EXPR )` | 字节容器 | uint32 字节长度 + 原始字节 | 由 `TO_EXPR` / `FROM_EXPR` 决定 |

### 10.1 Qt 用法

```cpp
#include <QByteArray>
#include <QList>
#include <QMap>
#include <QString>

#include "yy/yypack_fields.h"

// 序列容器：QList<T> / QVector<T> / QSet<T> 都能用
YY_PACK_AS_SEQUENCE( QList );
YY_PACK_AS_SEQUENCE( QVector );

// 关联容器：QMap<K, V> / QHash<K, V>
YY_PACK_AS_ASSOC( QMap );
YY_PACK_AS_ASSOC( QHash );

// 文本容器：QString → UTF-8 字节
YY_PACK_AS_TEXT( QString,
                 v.toUtf8().toStdString(),
                 v = QString::fromUtf8( s.c_str() ) );

// 字节容器：QByteArray → 原始字节
YY_PACK_AS_BYTES( QByteArray,
                  std::string( v.constData(), v.size() ),
                  v = QByteArray( s.data(), static_cast<int>( s.size() ) ) );
```

声明完之后，`QList` / `QMap` / `QString` / `QByteArray` 就可以像 STL 容器一样作为结构体成员被序列化：

```cpp
struct DeviceConfig
{
    int              id;
    QList<int>       channels;
    QMap<QString, int> tags;
    QString          title;
};
YY_PACK_BUFFER( DeviceConfig, id, channels, tags, title );
YY_PACK_STREAM( DeviceConfig, id, channels, tags, title );
```

### 10.2 序列容器的追加接口

读回序列容器时，yytools 需要一个「追加元素」的接口，通过 traits 自动探测：

- 有 `push_back( value_type )` → 用它（STL 风格，如 `std::vector`）；
- 否则有 `append( value_type )` → 用它（Qt 风格，如 `QList`）。

两者都没有时编译报错。自定义容器只要实现其中之一即可。

### 10.3 扩展对文本 / 打印族同样生效

`IsPackText` / `IsPackBytes` 的判定优先级**高于**「可迭代容器」判定，因此 `QString` 不会被逐字符展开，而是作为一个整体字符串输出（带引号）；`QByteArray` 按原始字节输出。

### 10.4 边界说明

- 扩展只影响**显式声明**过的类型。`std::vector` / `std::map` 等 STL 容器走各自的既有分支，字节布局**逐字节不变**；
- 宏必须在**全局命名空间**调用（模板偏特化要求）；
- `TYPE` 必须已被声明（模板参数个数不限，宏内部用 `TYPE<A...>` 偏特化，兼容 Qt6 的多模板参数写法）；
- 关联容器的键类型须可默认构造（读回时先构造再插入）；
- `YY_PACK_AS_TEXT` / `YY_PACK_AS_BYTES` 的 `TO_EXPR` 形参名为 `v`（`const TYPE&`），`FROM_EXPR` 形参名为 `s`（`const std::string&`）与 `v`（`TYPE&`）。

---

## 十一、迁移指引

### 11.1 对照表

| 旧写法 | 新写法 |
| --- | --- |
| `YY_PACK_REFLECT( T, a, b, c );`<br>`YY_PACK_JSON( T, X(F(OE), b) );` | `YY_PACK_JSON( T, O(a), X(F(OE), b), O(c) );`<br>（不再需要 `YY_PACK_REFLECT`，成员列表要写全） |
| `YY_PACK_REFLECT( T, a, b, c );`<br>`std::string txt; YY_STRUCT_STR( obj, txt );` | `YY_PACK_TEXT( T, a, b, c );`<br>`std::string txt = yy::text::toString( obj, "obj" );` |
| `YY_PACK_REFLECT( T, a, b, c );`<br>`yy::DataStream ds; ds << obj;` | `YY_PACK_STREAM( T, a, b, c );`<br>`yy::DataStream ds; ds << obj;` |
| `YY_PACK_REFLECT( T, a, b, c );`<br>第三方结构体无法直接打印 | `YY_PACK_PRINT( T, a, b, c );`<br>`std::cout << obj << std::endl;` |
| `YY_PACK_REFLECT( T, a, b, c );`<br>`yy::DataStream ds; ds << obj;`（自建内存区） | `YY_PACK_BUFFER( T, a, b, c );`<br>`yy::buffer::write( obj, mem, cap, &used );` |

### 11.2 迁移要点

1. **`YY_PACK_REFLECT` 已移除**。各族宏各自独立声明成员，互不依赖；旧代码里「先 REFLECT 再 JSON」的两行直接合成一行 JSON 宏即可；
2. **成员列表要写全**。旧写法里 `YY_PACK_JSON` 只写「与默认不同的部分」，其余成员由反射自动吸收；新写法必须列出全部成员（`O(...)` 表示按默认规则处理）；
3. **JSON 之外的族没有「自动吸收」**。TEXT / PRINT / BUFFER / STREAM 都以宏里列出的成员为准；
4. **字段名与顺序以宏为准**。JSON 的字段名来自成员名（`A(...)` 可改别名），其余各族同样使用成员名，且**成员顺序即序列化顺序**，读写两端天然一致。

---

## 十二、注意事项

1. **宏必须在全局命名空间调用**。各族的宏生成模板显式特化（`yy::detail::TextFields<T>` 等），放进匿名 namespace 或其它 namespace 会编译报错。同理，结构体定义本身应在全局命名空间。
2. **嵌套类型需各自声明**。嵌套的结构体类型必须单独声明对应族的宏，否则不会被递归处理。
3. **JSON 族的 FLAG / `M` / `A` / `I` / `B` 在其它族不可用**。TEXT / PRINT / BUFFER / STREAM 的 MEMBER 宏只认 `O(...)` 与 `C(...)`；误写会编译报错，这是刻意设计 —— 让误用在编译期暴露，而不是被静默忽略。
4. **成员上限 30**。基础宏是单层展开，最多 30 个成员；MEMBER 宏是两级展开（分组列表 → 组成员），每级最多 30 项：单个 `O(...)` 分组内最多 30 个成员，分组列表本身最多 30 个分组。超出会在编译期报错。
5. **`toDeclaration` 不含成员类型**。yytools 不提供「成员类型名字符串」（C++17 无反射），所以 `yy::text::toDeclaration` 只输出字段名与取值，类型信息需由调用方（代码生成器）自行补全。
6. **同一个成员不要同时出现在 `O(...)` 与 `C(...)`**。那会让该成员被写两遍、读两读。
7. **同一类型只能选基础宏或 MEMBER 宏其一**。两者生成完全相同的 traits，同时使用会因 traits 显式特化重复而编译报错。
8. **各族的 `C` 互相独立**。TEXT / PRINT 的 `C` 是格式化函数；BUFFER / STREAM 的 `C` 是编解码函数对。同一成员在两族里的特殊处理要分别实现。
9. **二进制读写的两端必须同族**。用 BUFFER 写就用 BUFFER 读，用 STREAM 写就用 STREAM 读 —— 两族的字节布局可能不同，混用会解析出错误的值。
10. **自定义编解码函数返回 `false` 即表示失败**，此时 `yy::buffer::write` / `read` 与 `DataStream::write` / `read` 都会返回 `false`，可通过 `errorString()` 取错误描述。
11. **TEXT 族与 PRINT 族在嵌套成员上的注意事项**：顶层对象按各自族的成员列表渲染（两族顺序可以不同）；但**嵌套成员**的渲染统一走 TEXT 族的元数据 —— 即嵌套类型若同时声明了 TEXT 与 PRINT，嵌套部分始终按 TEXT 族的成员顺序与自定义格式化函数渲染。TEXT / PRINT 的两族元数据虽然独立，但嵌套渲染目前未区分族上下文（与 BUFFER / STREAM 的族上下文机制不同）。若两族对嵌套成员的形态要求不同，请在嵌套类型上只声明需要的那一族，或让两族的嵌套成员列表保持一致。

---

## 十三、与旧 API 的关系

重构是**新增**而非替换，旧 API 全部保留、行为不变：

| 旧 API | 状态 | 说明 |
| --- | --- | --- |
| `yy::structToStr( obj, name )` | **仍然可用，行为不变** | 结构体可读字符串，成员来源改为 `YY_PACK_STRUCT_STR` |
| `YY_STRUCT_STR( obj, out )` | **仍然可用，行为不变** | `yy::structToStr` 的宏形式 |
| `yy::DataStream` | **仍然可用，行为不变** | 现有方法签名与语义全部保留；自定义结构体用 `YY_PACK_STREAM` 声明 |
| `yypack::json_pack::encode` / `decode` / `decode_file` | **仍然可用，行为不变** | JSON 编解码入口 |
| `YY_PACK_JSON` | **仍然可用，行为不变** | JSON 族宏 |
| `YY_PACK_REFLECT` | **已移除，不再对用户开放** | 各族宏各自独立声明成员，互不依赖 |

`yy::DataStream` 本次新增的公开接口：

| 新接口 | 说明 |
| --- | --- |
| `DataStream::writeTo( void* mem, size_t capacity )` | 静态工厂：构造写入外部内存区的数据流 |
| `DataStream::readFrom( const void* data, size_t size )` | 静态工厂：构造读取外部只读内存区的数据流（零拷贝） |
| `dataPtr()` | 取数据首地址（外部区模式返回调用方地址；内部缓冲模式返回内部 vector 地址，配合 `size()` 使用） |
| `saveToFile( path )` | 把已写入的数据以二进制方式落盘 |
| `loadFromFile( path )` | 从文件载入数据并切换到读模式 |
| `setBinaryFamily( family )` / `binaryFamily()` | 读写二进制族上下文（`DataStream::BinaryFamily::None / Buffer / Stream`） |
| 移动构造与移动赋值 | `DataStream` 含游标，原本不可拷贝，现支持移动 |

`DataStream::Status` 枚举新增 `OpenFailed`（文件打开 / 读取失败）。

新增的各族 API：

| 新 API | 头文件 |
| --- | --- |
| `YY_PACK_TEXT` / `yy::text::toString` / `yy::text::toDeclaration` | `yy/yypack_text.h` |
| `YY_PACK_PRINT` | `yy/yypack_print.h` |
| `YY_PACK_BUFFER` / `yy::buffer::write` / `yy::buffer::read` / `yy::BufferWriter` / `yy::BufferReader` | `yy/yypack_buffer.h` |
| `YY_PACK_STREAM` | `yy/yypack_stream.h` |
| `YY_PACK_TEXT_MEMBER` / `YY_PACK_PRINT_MEMBER` / `YY_PACK_BUFFER_MEMBER` / `YY_PACK_STREAM_MEMBER` | 对应的四个头文件 |
| `YY_PACK_AS_SEQUENCE` / `YY_PACK_AS_ASSOC` / `YY_PACK_AS_TEXT` / `YY_PACK_AS_BYTES` | `yy/yypack_fields.h` |

### 对应示例程序

仓库 `demo/` 目录下提供了可直接编译运行的示例：

| 示例 | 覆盖内容 |
| --- | --- |
| `demo/demo_yypack_all.cpp` | TEXT / PRINT / BUFFER / STREAM / JSON 族及 TOML / XML 演示 |
| `demo/demo_yypack_members.cpp` | `YY_PACK_MEMBERS` 一次登记 + 各族 `_X` 派生复用（含 JSON_X 驱动 XML） |

---

## 十四、部分成员声明与缺失字段语义

三个健壮性约定，各族一致：

1. **宏只声明一部分成员是合法用法**。结构体成员可以多于宏声明的成员，未声明的成员只是不参与该族的编解码 / 输出，编译与运行均不报错。例如结构体有 8 个成员，`YY_PACK_JSON( T, O(id), O(name) )` 只声明两个，其余 6 个照常存在于对象里，只是不进 JSON。

2. **双向族与单向族的能力边界**：
   - **双向**（可往返）：JSON 族（`YY_PACK_JSON`，同时驱动 `json_pack` 与 `xml_pack`）、TOML 族（`YY_PACK_TOML`）、BUFFER / STREAM 二进制族；
   - **单向**（只出不进）：TEXT 族（`toString` / `toDeclaration`）、PRINT 族（`operator<<`）、STRUCT_STR 族（`structToStr`）。这些族把结构体渲染成文本，但**不承诺**能从文本还原结构体——文本形态不含类型信息，不要尝试反向解析。

3. **缺失字段的两种语义**（仅对双向族的解码）：
   - `decode` / `decode_file` 是 **merge 语义**：目标对象先由调用方预置（建议 `T{}`），文本里缺失的字段保留预置值；文本里多出的未知字段被忽略。M（必填）字段缺失仍会失败；
   - `decode_default` / `decode_file_default` 是 **值初始化语义**：先构造 `T{}` 再解码，缺失字段恒为类型默认值（未初始化对象也不会残留垃圾值）；解码失败时原值整体不动。

   位域（`B` 组）成员缺失时同样保留预置值，不会回写 0。

```cpp
struct Config
{
    int         id;
    std::string name;    // 声明了
    double      ratio;   // 声明了
    int         unused;  // 未声明：不参与编解码
};
YY_PACK_JSON( Config, O( id ), O( name ), O( ratio ) );

Config a { 7, "cam0", 1.5, 42 };
yypack::json_pack::encode( a );             // {"id":7,"name":"cam0","ratio":1.5}

Config b { 1, "preset", 2.5, 0 };
yypack::json_pack::decode( "{\"id\":5}", b );          // b.name 仍为 "preset"
Config c;
yypack::json_pack::decode_default( "{\"id\":5}", c );  // c.name 为 ""（类型默认值）
```

---

## 十五、成员注册表：`YY_PACK_MEMBERS` 与派生宏

若同一个结构体要同时接多个族，可以把成员列表只写一次：

```cpp
#include "yy/yypack_member.h"
#include "yy/yypack_text.h"
#include "yy/yypack_print.h"
#include "yy/yypack_json.h"
#include "yy/yypack_toml.h"
#include "yy/yypack_struct_str.h"
#include "yy/yypack_buffer.h"
#include "yy/yypack_stream.h"

struct SensorSample
{
    int         id;
    std::string name;
    double      value;
};

// 1. 登记唯一事实源（只登记普通成员，不产生任何族能力）
YY_PACK_MEMBERS( SensorSample, id, name, value );

// 2. 按需声明各族默认能力（等价于全 O 组 / 裸成员版本的完整宏）
YY_PACK_TEXT_X( SensorSample );
YY_PACK_PRINT_X( SensorSample );
YY_PACK_JSON_X( SensorSample );
YY_PACK_TOML_X( SensorSample );
YY_PACK_STRUCT_STR_X( SensorSample );
YY_PACK_BUFFER_X( SensorSample );
YY_PACK_STREAM_X( SensorSample );
```

约束与边界：

- `YY_PACK_MEMBERS` 与各族完整宏**互不冲突**（注册表独立于各族 traits 容器），同一类型可对 A 族用 `_X`、对 B 族用完整宏；
- **同族内 `_X` 与完整宏（含 MEMBER 宏）二选一**，重复声明会因 traits 特化重复而编译报错；
- `_X` 派生只覆盖“普通成员”默认语义，**不携带** FLAG / 别名 / 必填 / C 组自定义等修饰；需要修饰时仍写该族的完整宏；
- 派生顺序严格等于 `YY_PACK_MEMBERS` 的登记顺序；宏须在全局命名空间调用。

---

## 十六、TOML 族：`YY_PACK_TOML`

`yy/yypack_toml.h` 一行 include 同时获得 `YY_PACK_TOML` 宏与 `yypack::toml_pack` API。

```cpp
#include "yy/yypack_toml.h"

struct DeviceConfig
{
    int              id;
    std::string      name;
    std::string      serial;
    std::vector<int> channels;
};
YY_PACK_TOML( DeviceConfig, O( id, name ), M( serial ), O( channels ) );

DeviceConfig cfg { 1, "cam0", "SN-001", { 1, 2, 3 } };
std::string text = yypack::toml_pack::encode( cfg );

DeviceConfig out {};
std::string  err;
bool ok = yypack::toml_pack::decode( text, out, &err );
```

要点：

- TOML 使用**独立 traits**（`is_yypack_toml_out<T>`），与 `YY_PACK_JSON` 互不干扰；同一类型要同时支持 TOML 与 JSON，需分别声明两个宏（或 `YY_PACK_TOML_X` + `YY_PACK_JSON_X`）；
- 分组语法（`O / M / X / A / AF / I / B / C / E`）与 FLAG（`OE / EN / M / SL`）与 JSON 族一致；
- 解码缺失字段语义与其他双向族一致：`decode` / `decode_file` 为 merge 语义，`decode_default` / `decode_file_default` 先值初始化再解码；
- TOML 无 null 类型：`EN` 在 TOML 下退化为不输出；注释与原始格式不保留（toml++ 序列化固有行为）；日期时间按字符串直存，不解构为 TOML 原生日期时间类型；
- 错误通过 `bool` 返回并写入 `err`（含行/列或 `decode toml fail`），不向调用方抛异常。

---

## 十七、XML 后端：`yypack::xml_pack`

XML 后端与 JSON 族**共用 `YY_PACK_JSON` 宏声明**（同一份声明同时驱动 `json_pack` 与 `xml_pack`），仅需额外 include `yy/yypack_xml.h`：

```cpp
#include "yy/yypack_xml.h"

// 结构体声明沿用 YY_PACK_JSON（或 YY_PACK_JSON_X 派生）
std::string xml = yypack::xml_pack::encode( cfg, "DeviceConfig" );  // 必须传根元素名
DeviceConfig out {};
std::string  err;
bool ok = yypack::xml_pack::decode( xml, out, &err );
```

XML 专属修饰（与 xpack XML 语义一致）：

| 写法 | 含义 |
| --- | --- |
| `F(ATTR)` | 编码为元素属性 `<node attr="v">`；解码时元素缺失回退查属性 |
| `F(XML_CONTENT)` | 编码为当前元素的文本内容 |
| 别名 `xml:vl@elem` | 数组元素标签（默认与容器同名） |
| 别名 `xml:...,sbs` | 数组无容器标签、元素平铺 |
| 别名 `xml:...,cdata` | 值走 CDATA 节点 |
