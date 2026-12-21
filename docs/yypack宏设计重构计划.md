# yypack 宏族设计重构计划（第 3 版 · 待审核）

> 状态：**草案，等待审核**。本文只描述计划，尚未改动任何实现代码。
>
> **版本演进**
>
> - 第 1 版：提「统一字段元数据 + 用途宏」
> - 第 2 版：提「按用途划分 5 个宏 + 3 个复合宏」，`YY_PACK_REFLECT` 降级为内部
> - **第 3 版（本文）**：根据反馈修订 ——
>   1. **JSON 的 FLAG 是 JSON 独享的**，其他宏族不识别、不照料；
>   2. **本期不做复合宏**，一个宏只实现一个功能；
>   3. **每个宏族都有自己独立的成员级自定义转换能力**。

---

## 一、修订要点

### 1.1 反馈一：JSON 的 FLAG 独享，其他宏不照料

**结论**：每个宏族有**自己独立的语法与修饰符集合**。JSON 的 `F(OE)` / `F(EN)` / `F(SL)` / `M` / `A` / `I` / `B` 这些概念，**其它族既不识别、也不解析、更不会「顺便支持」**。

**为什么重要**：JSON 的 FLAG 是为「文本格式语义」设计的（省略空值、空值转 null、数组单行、必填、别名、继承、位域、自定义编解码）。让 BUFFER / STREAM 去理解这些纯属负担 —— 二进制格式里没有「空值省略」这回事，位域在二进制里是原生字段而非修饰。

**落地方式**：

| 族     | 识别什么                                                                              | **不**识别什么                             |
| ------ | ------------------------------------------------------------------------------------- | ------------------------------------------------ |
| JSON   | `O` `X` `M` `A` `AF` `I` `B` `C` + `F(OE/EN/M/SL/ATTR/XML_CONTENT)` | —                                               |
| TEXT   | `O` `C`（+ 自己的 `F(...)` 若将来需要）                                         | JSON 的任何 FLAG / `M` / `A` / `I` / `B` |
| PRINT  | `O` `C`                                                                           | 同上                                             |
| BUFFER | `O` `C`                                                                           | 同上                                             |
| STREAM | `O` `C`                                                                           | 同上                                             |

### 1.2 反馈二：本期不做复合宏

**结论**：删除 `YY_PACK_TEXTUAL` / `YY_PACK_BINARY` / `YY_PACK_ALL`。

**原因**：复合宏要「一份参数透传多个族」，就必须让各族**共享同一套参数语法** —— 而这恰恰会逼着非 JSON 族去照料 JSON 的 FLAG（反馈一要消除的东西）。复合宏与「族自治」在设计上互斥。

**代价与接受**：一个结构体若同时要 JSON 和二进制，成员列表要写两遍 —— 但**两遍的修饰语义各自纯粹**，没有交叉污染：

```cpp
YY_PACK_JSON  ( DeviceConfig, O(id), X(F(OE), name), O(channels) );
YY_PACK_STREAM( DeviceConfig, id, name, channels );
```

**将来若需要复合宏**（列为后续演进，不在本期）：只能有两种路子 ——

- (a) 定义一个**族中立**的成员描述语法（纯成员名 + 族无关修饰），复合宏按族翻译后再喂给各族；
- (b) 复合宏接受**每族一段参数**（`JSON(...), STREAM(...)`），啰嗦但不污染。
  两者都需要族内语法先稳定，故本期不做。

### 1.3 反馈三：每个族都要支持成员级特殊处理

**结论**：每个族都提供自己的 `C` 组 —— 「对某个成员使用自定义转换」。

各族 `C` 的语义不同，但**形态一致**（都是「一个成员 + 一个自定义转换」）：

| 族     | `C` 的含义                   | 自定义函数签名                                                                                                                |
| ------ | ------------------------------ | ----------------------------------------------------------------------------------------------------------------------------- |
| JSON   | 自定义编解码（沿用 xpack）     | `bool enc(obj, self, name, val, ext)` + `bool dec(obj, self, name, val, ext)`                                             |
| TEXT   | 自定义**格式化**为字符串 | `std::string fmt(const MemberType& val, const char* name)`                                                                  |
| PRINT  | 自定义**紧凑格式化**     | `std::string fmt(const MemberType& val, const char* name)`                                                                  |
| BUFFER | 自定义**二进制编码**     | `bool enc(Writer& w, const MemberType& val, const char* name)` + `bool dec(Reader& r, MemberType& val, const char* name)` |
| STREAM | 自定义**二进制编解码**   | 同 BUFFER（Writer/Reader 为 `yy::DataStream`）                                                                              |

**要点**：TEXT / PRINT / BUFFER / STREAM 的 `C` **与 JSON 的 `C` 无关**，各自独立定义、各自独立解析。JSON 族之外不出现 `F(...)`、不出现 `M`/`A`/`I`/`B`。

---

## 二、总体架构

### 2.1 五族自治 + 共享底层

```
┌───────────────────────────────────────────────────────────────────────┐
│  用途族（完全自治：各自语法、各自修饰符、各自元数据）                    │
│                                                                       │
│   JSON 族        TEXT 族        PRINT 族       BUFFER 族     STREAM 族 │
│   O X M A I B C  O C           O C            O C           O C        │
│   F(OE/EN/…)     （无 JSON      （无 JSON      （无 JSON     （无 JSON   │
│                  FLAG）          FLAG）          FLAG）        FLAG）     │
│      ↓              ↓              ↓              ↓             ↓      │
│  JsonFields<T>  TextFields<T>  PrintFields<T> BufferFields<T> …       │
└───────────────┬───────────────────────────────────────────────────────┘
                ▼
┌───────────────────────────────────────────────────────────────────────┐
│  共享底层实现（一份代码，各族调用）                                     │
│  · 字段遍历原语（按 tuple 顺序逐字段迭代）                              │
│  · 类型分派（算术 / 字符串 / 容器 / 嵌套结构体 / 数组 / optional …）      │
│  · 容器编解码原语（长度前缀、元素递归）                                 │
│  · 内存区读写原语（容量边界、越界保护、截断检测）                        │
│  · 字符串格式化原语（浮点精度、转义、引号）                             │
└───────────────────────────────────────────────────────────────────────┘
```

**「共同部分用一份实现」的落点**：共享的是**代码**，不是**声明**。各族各自声明字段，但字段的编码/解码/格式化都调用同一批底层原语 —— 与你的原意一致。

### 2.2 各族元数据互不干涉

| 族     | 元数据载体                      | 存放内容                                   |
| ------ | ------------------------------- | ------------------------------------------ |
| JSON   | `yy::detail::JsonFields<T>`   | (成员名, 成员指针, JSON FLAG, 别名, codec) |
| TEXT   | `yy::detail::TextFields<T>`   | (成员名, 成员指针, codec)                  |
| PRINT  | `yy::detail::PrintFields<T>`  | (成员名, 成员指针, codec)                  |
| BUFFER | `yy::detail::BufferFields<T>` | (成员名, 成员指针, codec)                  |
| STREAM | `yy::detail::StreamFields<T>` | (成员名, 成员指针, codec)                  |

**没有跨族的统一视图** —— 避免出现「某个族被迫去理解别的族的修饰」。

`yy::YYReflectTraits<T>`（旧的 `YY_PACK_REFLECT` 产物）**仅作为兼容层保留**：给老代码的 `DataStream` 用，新宏不依赖它。

### 2.3 各族的解析入口

| 族     | 宏                 | 生成的类型级标记                                                            |
| ------ | ------------------ | --------------------------------------------------------------------------- |
| JSON   | `YY_PACK_JSON`   | `is_yypack_json<T>` + `__yy_pack_encode_out` / `__yy_pack_decode_out` |
| TEXT   | `YY_PACK_TEXT`   | `is_yypack_text<T>`                                                       |
| PRINT  | `YY_PACK_PRINT`  | `is_yypack_print<T>` + `operator<<`                                     |
| BUFFER | `YY_PACK_BUFFER` | `is_yypack_buffer<T>`                                                     |
| STREAM | `YY_PACK_STREAM` | `is_yypack_stream<T>`                                                     |

---

## 三、使用示例（重点）

> 统一假定：
>
> ```cpp
> struct DeviceConfig
> {
>     int              id;
>     std::string      name;
>     std::vector<int> channels;
> };
> ```

### 3.1 JSON 族：`YY_PACK_JSON`

#### 3.1.1 基本用法

```cpp
#include "yy/yypack_json.h"

// 一次宏：生成 JSON 编解码 + 登记 JSON 族字段元数据
YY_PACK_JSON( DeviceConfig,
              O(id),
              X(F(OE), name),        // OE：空值不输出
              X(F(SL), channels) );   // SL：pretty 输出时数组单行
```

调用：

```cpp
DeviceConfig cfg { 7, "cam0", { 1, 2, 3 } };

std::string compact = yypack::json_pack::encode( cfg );
std::string pretty  = yypack::json_pack::encode( cfg, 4, ' ' );

DeviceConfig out;
std::string  err;
bool ok = yypack::json_pack::decode( compact, out, &err );
```

#### 3.1.2 JSON 族的完整分组（**这些是 JSON 独享的**）

```cpp
// O：普通成员
YY_PACK_JSON( Plain, O( id, name ) );

// X + F：字段 FLAG（OE / EN / M / SL / ATTR / XML_CONTENT）
YY_PACK_JSON( Flagged, X(F(OE), name ), X(F(EN, OE), items ), M(id) );

// A：别名（可按后端分别指定）
YY_PACK_JSON( Aliased, A( uid, "id xml:xid" ), O(name) );

// AF：别名 + FLAG
YY_PACK_JSON( AliasFlag, AF(F(OE), name, "n"), O(id) );

// I：继承基类成员
YY_PACK_JSON( Derived, I(Base1, Base2), A(uid, "id"), O(name) );

// B：位域
YY_PACK_JSON( BitField, B(F(0), ver, len), O(name) );

// C：自定义编解码（JSON 族语义）
YY_PACK_JSON( Custom, C( hexint, F(0), uid ), O(name) );
```

> 上述 `F(...)`、`M`、`A`、`I`、`B` **只出现在 JSON 族**。其它族遇到这些写法会直接编译报错（未识别的分组），而不是「忽略」。

#### 3.1.3 第三方结构体

```cpp
#include <sys/time.h>

YY_PACK_JSON( timeval, O( tv_sec, tv_usec ) );

timeval      tv { 1700000000, 500 };
std::string  text = yypack::json_pack::encode( tv );
```

#### 3.1.4 衍生格式（后续阶段）

```cpp
// 命名与用法对称，各自独立解析，不共享 FLAG
YY_PACK_XML  ( DeviceConfig, O(id), O(name), O(channels) );
YY_PACK_YAML ( DeviceConfig, O(id), O(name), O(channels) );
```

### 3.2 TEXT 族：`YY_PACK_TEXT`（结构体 → 字符串，供代码生成器）

#### 3.2.1 基本用法

```cpp
#include "yy/yypack_text.h"

// 基础宏：成员直接列（全部常规成员）
YY_PACK_TEXT( DeviceConfig, id, name, channels );

// MEMBER 宏：需要成员级自定义时，必须列全全部成员
YY_PACK_TEXT_MEMBER( DeviceConfig,
                     O(id),
                     C( formatMoney, price ),
                     O(name, channels) );
```

调用：

```cpp
DeviceConfig cfg { 7, "cam0", { 1, 2, 3 } };

// 形态 A：可读值（多行，带字段名）
std::string v = yy::text::toString( cfg );
// DeviceConfig cfg = {
//     .id = 7,
//     .name = "cam0",
//     .channels = { 1, 2, 3 },
// };

// 形态 B：代码声明（带类型）—— 代码生成器直接消费
std::string d = yy::text::toDeclaration( cfg, "cfg" );
// DeviceConfig cfg
// {
//     int              id = 7;
//     std::string      name = "cam0";
//     std::vector<int> channels = { 1, 2, 3 };
// };
```

> 老的 `yy::structToStr` / `YY_STRUCT_STR` 保留，内部转调 `yy::text::toString`。

#### 3.2.2 成员级自定义格式化（TEXT 族自己的 `C`）

```cpp
// 用户自定义：成员值 + 字段名 → 字符串
std::string formatMoney( const double& value, const char* field )
{
    char buf[ 64 ];
    std::snprintf( buf, sizeof( buf ), "%.2f CNY", value );
    return buf;
}

struct Order
{
    int      id;
    double   price;
    bool     paid;
};

YY_PACK_TEXT( Order,
              O(id),
              C( formatMoney, price ),   // 只有 price 特殊处理
              O(paid) );
```

输出：

```
Order order = {
    .id = 42,
    .price = "12.50 CNY",
    .paid = 1,
};
```

**要点**：TEXT 族的 `C` 只认 `C(func, member)` —— 没有 `F(...)`、没有 `M`/`A`/`I`/`B`。想在 TEXT 里表达「必填」是没有意义的，TEXT 族不会去理解这些。

### 3.3 PRINT 族：`YY_PACK_PRINT`（重载 `operator<<`）

#### 3.3.1 基本用法

```cpp
#include "yy/yypack_print.h"

// 基础宏：成员直接列（全部常规成员）
YY_PACK_PRINT( DeviceConfig, id, name, channels );

// MEMBER 宏：需要成员级自定义时，必须列全全部成员
YY_PACK_PRINT_MEMBER( DeviceConfig,
                      O(id),
                      C( formatMoneyCompact, price ),
                      O(name, channels) );
```

调用：

```cpp
DeviceConfig cfg { 7, "cam0", { 1, 2, 3 } };

std::cout << cfg << std::endl;
// DeviceConfig{id=7, name="cam0", channels={1,2,3}}
```

要点：

- 生成的 `operator<<` 位于**调用宏时所处的命名空间**（全局结构体 → 全局命名空间），符合 C++ 运算符查找规则；
- 第三方结构体同样适用 —— 在能看见该类型的命名空间里写一次宏即可，不修改其定义；
- 单行紧凑，适合日志。

#### 3.3.2 成员级自定义格式化（PRINT 族自己的 `C`）

```cpp
std::string formatMoneyCompact( const double& value, const char* field )
{
    return std::to_string( static_cast<long long>( value ) ) + "CNY";
}

YY_PACK_PRINT_MEMBER( Order, O(id), C( formatMoneyCompact, price ), O(paid) );

std::cout << order << std::endl;
// Order{id=42, price=12CNY, paid=1}
```

### 3.4 BUFFER 族：`YY_PACK_BUFFER`（指定内存区域写入 / 读取解析）

#### 3.4.1 基本用法

```cpp
#include "yy/yypack_buffer.h"

// 基础宏：成员直接列（全部常规成员）
YY_PACK_BUFFER( DeviceConfig, id, name, channels );

// MEMBER 宏：需要成员级自定义时，必须列全全部成员
YY_PACK_BUFFER_MEMBER( DeviceConfig,
                       O(id),
                       C( encodeVarint, decodeVarint, price ),
                       O(name, channels) );
```

调用（自由函数式）：

```cpp
DeviceConfig cfg { 7, "cam0", { 1, 2, 3 } };

uint8_t mem[ 256 ];
size_t  used = 0;

// 写入调用方提供的内存区；容量不足返回 false（不越界、不部分写入）
bool ok = yy::buffer::write( cfg, mem, sizeof( mem ), &used );

// 从内存区解析
DeviceConfig out;
size_t      pos = 0;
bool ok2 = yy::buffer::read( out, mem, used, &pos );   // pos = 已消费字节数
```

调用（面向对象式）：

```cpp
yy::BufferWriter w( mem, sizeof( mem ) );
w << cfg;
bool ok = w.ok();
size_t used = w.written();
```

要点：

- 内存区由调用方提供，写入严格受容量约束；容器元素个数受 `maxElementCount` 限制，防恶意包导致巨量分配；
- 读取时校验长度，截断 / 非法数据返回 `false`；
- 底层复用共享的字段编码原语，只是存储目标从自增长容器换成外部内存区。

#### 3.4.2 成员级自定义二进制编码（BUFFER 族自己的 `C`）

自定义编解码需要一对函数（Writer/Reader 分别是 `yy::BufferWriter` / `yy::BufferReader`）：

```cpp
// 紧凑 varint 编码示例
bool encodeVarint( yy::BufferWriter& w, const uint32_t& value, const char* name )
{
    uint32_t v = value;
    do {
        uint8_t byte = static_cast<uint8_t>( v & 0x7F );
        v >>= 7;
        if ( v != 0 ) { byte |= 0x80; }
        if ( !w.writeByte( byte ) ) { return false; }
    } while ( v != 0 );
    return true;
}

bool decodeVarint( yy::BufferReader& r, uint32_t& value, const char* name )
{
    uint32_t v = 0;
    int      shift = 0;
    uint8_t  byte = 0;
    do {
        if ( !r.readByte( byte ) ) { return false; }
        v |= static_cast<uint32_t>( byte & 0x7F ) << shift;
        shift += 7;
    } while ( ( byte & 0x80 ) != 0 && shift < 35 );
    value = v;
    return true;
}

struct Header { uint32_t id; uint32_t size; };

YY_PACK_BUFFER_MEMBER( Header,
                     O(id),
                     C( encodeVarint, decodeVarint, id ),   // id 用 varint
                     O(size) );
```

### 3.5 STREAM 族：`YY_PACK_STREAM`（流式读写，可落文件）

#### 3.5.1 基本用法

```cpp
#include "yy/yypack_stream.h"

// 基础宏：成员直接列（全部常规成员）
YY_PACK_STREAM( DeviceConfig, id, name, channels );

// MEMBER 宏：需要成员级自定义时，必须列全全部成员
YY_PACK_STREAM_MEMBER( DeviceConfig,
                       O(id),
                       C( encodeVarint, decodeVarint, price ),
                       O(name, channels) );
```

调用：

```cpp
DeviceConfig cfg { 7, "cam0", { 1, 2, 3 } };

yy::DataStream ds;
ds.setByteOrder( yy::ByteOrder::BigEndian );
ds.setVersion( 1 );
ds.writeHeader();
ds << cfg << cfg;                       // 连续写入多个对象

bool saved = ds.saveToFile( "cfg.bin" );  // 本期新增

yy::DataStream in;
bool loaded = in.loadFromFile( "cfg.bin" );  // 本期新增
in.readHeader();
DeviceConfig back;
in >> back;
```

要点：

- `yy::DataStream` 现有 `<<` / `>>` / 字节序 / 版本号 / 容器支持全部保留；
- **本期新增** `saveToFile` / `loadFromFile`；
- 现状是「有字段元数据就能 `<<`」（隐式）。改造后为**显式标记 + 元数据**双条件，更可控；同时**保留对旧反射类型的兼容**（老 `YY_PACK_REFLECT` 的类型仍可 `<<`）。

#### 3.5.2 成员级自定义编解码（STREAM 族自己的 `C`）

与 BUFFER 族同构，Writer/Reader 为 `yy::DataStream`：

```cpp
bool encodeVarintDs( yy::DataStream& w, const uint32_t& value, const char* name );
bool decodeVarintDs( yy::DataStream& r, uint32_t& value, const char* name );

YY_PACK_STREAM_MEMBER( Header, O(id), C( encodeVarintDs, decodeVarintDs, id ), O(size) );
```

> BUFFER 与 STREAM 的 `C` **签名相似但类型不同**（`BufferWriter` vs `DataStream`），故两份都要写。可以后续提供一层适配，但本期不做 —— 这也是「族自治」的代价。

### 3.6 多用途并存（本期推荐写法）

```cpp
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
```

成员列表写两遍，但**两遍的修饰语义各自纯粹**：JSON 那遍的 `OE`/`SL` 不会泄漏到二进制族。

若某些成员在两族里都需要特殊处理，则两族各写各的 `C`（TEXT 的格式化函数与 STREAM 的编解码函数本来也是两回事）。

### 3.7 组合场景总览

| 需求                    | 写法                                          | 成员列表写几次    |
| ----------------------- | --------------------------------------------- | ----------------- |
| 只要 JSON               | `YY_PACK_JSON(T, O(id), O(name))`           | 1                 |
| 只要 XML                | `YY_PACK_XML(T, O(id), O(name))`            | 1                 |
| 只要字符串              | `YY_PACK_TEXT(T, id, name)`                 | 1                 |
| 只要 `std::cout` 打印 | `YY_PACK_PRINT(T, id, name)`                | 1                 |
| 只要内存区二进制        | `YY_PACK_BUFFER(T, id, name)`               | 1                 |
| 只要流式二进制          | `YY_PACK_STREAM(T, id, name)`               | 1                 |
| JSON + 二进制           | 两个宏各一份列表                              | 2（各带本族修饰） |
| 第三方结构体 + JSON     | `YY_PACK_JSON(timeval, O(tv_sec, tv_usec))` | 1                 |

> **不再需要 `YY_PACK_REFLECT`**，也**本期没有复合宏**。

### 3.8 嵌套与容器

```cpp
struct Point { int x; int y; };
struct CameraCfg
{
    int              id;
    Point            offset;
    float            gains[ 2 ];
    std::string      name;
    std::vector<int> channels;
};

YY_PACK_JSON( Point, O(x), O(y) );   // 嵌套类型各自声明
YY_PACK_JSON( CameraCfg, O(id), O(offset), O(gains), O(name), O(channels) );
```

| 族              | 嵌套结构体   | C 数组            | STL 容器                                                              |
| --------------- | ------------ | ----------------- | --------------------------------------------------------------------- |
| JSON            | 递归编解码   | 数组              | vector / list / deque / set / map / pair / tuple / optional / variant |
| TEXT            | 递归打印     | 递归打印          | 按值展开                                                              |
| PRINT           | 递归紧凑打印 | 递归打印          | 紧凑展开                                                              |
| BUFFER / STREAM | 递归读写     | 长度前缀 + 逐元素 | uint32 长度前缀                                                       |

### 3.9 API 类总表

| 类 / 函数                                                    | 头文件                         | 现状 | 计划                                          |
| ------------------------------------------------------------ | ------------------------------ | ---- | --------------------------------------------- |
| `yypack::json_pack::encode` / `decode` / `decode_file` | `yy/yypack_json.h`           | 已有 | 不变                                          |
| `yy::structToStr` / `YY_STRUCT_STR`                      | `yy/yypack_struct_str.h`     | 已有 | **保留**，转调 `yy::text::toString`   |
| `yy::text::toString` / `toDeclaration`                   | `yy/yypack_text.h`（新增）   | —   | 新增                                          |
| `yy::buffer::write` / `read`                             | `yy/yypack_buffer.h`（新增） | —   | 新增                                          |
| `yy::BufferWriter` / `yy::BufferReader`                  | `yy/yypack_buffer.h`（新增） | —   | 新增                                          |
| `yy::DataStream`                                           | `yy/yypack_data_stream.h`    | 已有 | 保留 + 新增 `saveToFile` / `loadFromFile` |

---

## 四、共享底层的具体内容

各族**声明**独立，但以下**实现**只有一份：

| 共享件         | 位置                   | 各族如何调用                                                             |
| -------------- | ---------------------- | ------------------------------------------------------------------------ |
| 字段遍历原语   | `yy/yypack_fields.h` | 各族用自己的元数据 tuple 迭代                                            |
| 类型分派       | `yy/yypack_fields.h` | `PackValueTraits<T>`：算术 / 字符串 / 数组 / 容器 / optional / variant |
| 容器编解码     | `yy/yypack_codec.h`  | 长度前缀 + 元素递归，各族共用                                            |
| 内存区读写原语 | `yy/yypack_buffer.h` | BUFFER 族直接使用；STREAM 族复用其编码逻辑                               |
| 格式化原语     | `yy/yypack_text.h`   | TEXT（多行）/ PRINT（单行）共用取值格式化，只是排版不同                  |
| 嵌套递归规则   | 各族内                 | 规则一致：嵌套类型需各自声明对应族的宏                                   |

**不做跨族统一视图**：没有 `YYPackFields<T>` 这种「谁来取都行」的东西 —— 取哪个族的字段，只能由该族自己决定。

---

## 五、兼容与迁移

### 5.1 兼容性承诺

- **保留**：`YY_PACK_JSON`、`YY_STRUCT_STR`、`yy::structToStr`、`yypack::json_pack::*`、`yy::DataStream` 现有方法签名与语义。
- **降级**：`YY_PACK_REFLECT` 保留可编译（deprecated + 迁移提示），不再是新宏的基础，文档不再推荐。
- **新增**：`YY_PACK_TEXT`、`YY_PACK_PRINT`、`YY_PACK_BUFFER`、`YY_PACK_STREAM`、`yy::text::*`、`yy::buffer::*`、`DataStream::saveToFile/loadFromFile`。
- 现有 demo / 单测**一行不改**即可继续通过。

### 5.2 迁移对照

```cpp
// 旧：JSON
YY_PACK_REFLECT( DeviceConfig, id, name, channels );
YY_PACK_JSON( DeviceConfig, X(F(OE), name), X(F(SL), channels) );
// 新
YY_PACK_JSON( DeviceConfig, O(id), X(F(OE), name), X(F(SL), channels) );

// 旧：字符串
YY_PACK_REFLECT( DeviceConfig, id, name, channels );
std::string txt;  YY_STRUCT_STR( cfg, txt );
// 新
YY_PACK_TEXT( DeviceConfig, id, name, channels );
std::string txt = yy::text::toString( cfg );

// 旧：流
YY_PACK_REFLECT( DeviceConfig, id, name, channels );
yy::DataStream ds;  ds << cfg;
// 新
YY_PACK_STREAM( DeviceConfig, id, name, channels );
yy::DataStream ds;  ds << cfg;

// 旧：打印（第三方结构体无法直接打印）
// 新
YY_PACK_PRINT( timeval, O(tv_sec, tv_usec) );
std::cout << tv << std::endl;
```

---

## 六、实施计划（分阶段，每阶段可独立验证）

### 阶段 1：抽出共享底层

- 新增 `yy/yypack_fields.h`：字段元数据载体、字段遍历原语、类型分派。
- 新增 `yy/yypack_codec.h`：容器 / 数组 / optional / variant 编解码原语。
- `yypack_reflect.h` 降级为兼容层（`YY_PACK_REFLECT` → deprecated）。
- `yypack_data_stream.h` / `yypack_struct_str.h` 改走共享底层。
- **验收**：52 个既有单测全绿；`structToStr` 输出与 `DataStream` 二进制**逐字节**不变。

### 阶段 2：TEXT 族 + PRINT 族

- 新增 `yy/yypack_text.h`：`yy::text::toString` / `toDeclaration`。
- 新增 `yy/yypack_print.h`：生成 `operator<<`。
- `yy::structToStr` / `YY_STRUCT_STR` 转调新实现（保留旧名）。
- 两族各自的 `C` 组（成员级自定义格式化）。
- **验收**：新单测覆盖两种输出形态、`operator<<`、嵌套、数组、自定义格式化。

### 阶段 3：BUFFER 族 + STREAM 族

- 新增 `yy/yypack_buffer.h`：`yy::buffer::write/read`、`yy::BufferWriter` / `yy::BufferReader`（严格容量约束）。
- `yy::DataStream` 增加 `saveToFile` / `loadFromFile`；类型支持改为「显式标记 + 元数据」，保留旧类型兼容。
- 两族各自的 `C` 组（成员级自定义二进制编解码）。
- **验收**：容量边界、截断包解析失败、文件往返、自定义 codec 用例。

### 阶段 4：JSON 族改造

- `YY_PACK_JSON` 自行登记 JSON 族元数据，不再强制依赖 `YY_PACK_REFLECT`。
- 保留「未显式声明成员自动吸收」能力（已有 JSON 族元数据时生效）。
- JSON 的 `F(...)` / `M` / `A` / `I` / `B` 语义**只在 JSON 族内解析**。
- **验收**：现有 `test_yypack_json.cpp` **一行不改**通过；新增单宏用例。

### 阶段 5：文档、示例、迁移指南

- 新增 `docs/yypack宏使用指南.md`：逐族用法 + 各族修饰符边界 + 迁移对照表。
- 更新 `README.md` / `README.en.md` 与 `docs/yytools已实现模块.md`。
- 新增 demo 覆盖五族；现有 demo 保留（兼容性证据）。

### 阶段 6：四端验证

PC（GCC 13）/ Android（NDK clang）/ QNX（aarch64）/ Win32（MinGW i686），口径与既有《双端编译测试报告》一致。

---

## 七、风险

| 风险                                                       | 影响                                     | 对策                                                                    |
| ---------------------------------------------------------- | ---------------------------------------- | ----------------------------------------------------------------------- |
| 各族元数据各存一份，同一类型重复存储                       | 编译期开销与二进制体积略增               | 元数据是编译期常量，不进二进制；编译期开销可接受                        |
| 各族语法不同 → 用户容易串用（如在 STREAM 里写 `F(OE)`） | 编译报错                                 | 报错文案明确提示「该语法属于 JSON 族」；文档逐族列出「识别 / 不识别」表 |
| `operator<<` 的命名空间 / ADL 问题                       | 找不到重载                               | 宏在调用处所在命名空间展开；文档明确「宏须在类型所在命名空间内调用」    |
| 内存区写入越界 / 恶意包巨量分配                            | 安全问题                                 | 写入严格受容量约束；读取对长度与元素个数设上限                          |
| 二进制格式变化                                             | 存量数据不兼容                           | 要求与现状**逐字节**比对；`DataStream` 格式不变，仅新增文件 API |
| 宏嵌套层数增加触发 MSVC 预处理器限制                       | Win32 编译失败                           | 复用 xpack 已验证的 L1/L2 展开基础设施；成员上限统一 **30**       |
| 各族 `C` 组的 Writer/Reader 类型不同                     | BUFFER 与 STREAM 的自定义 codec 要写两份 | 文档明示；后续可加一层 `yy::detail::VarintCodec` 之类的通用适配       |
| C++17 无反射，成员列表必须至少写一次                       | 无法零声明                               | 设计前提即如此                                                          |

---

## 八、需要你拍板的开放问题

| #  | 问题                                                                                                                         | 我的建议                                                       | 影响        |
| -- | ---------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------- | ----------- |
| 1  | 五族命名：`YY_PACK_JSON` / `YY_PACK_TEXT` / `YY_PACK_PRINT` / `YY_PACK_BUFFER` / `YY_PACK_STREAM`                  | 就用这五个                                                     | 仅命名      |
| 2  | 各族统一用 `O(...)` + `C(...)` 两个分组字母（JSON 族另有 `X/M/A/AF/I/B`）                                              | 就用 `O` / `C`，各族含义各自定义                           | 语法        |
| 3  | TEXT / PRINT 的 `C` 函数签名：`std::string fmt(const MemberType&, const char* name)`                                     | 就用这个（成员值形式，最贴近「对某个成员特殊处理」）           | API         |
| 4  | BUFFER / STREAM 的 `C` 签名：`enc(Writer&, const MemberType&, const char*)` + `dec(Reader&, MemberType&, const char*)` | 就用这个（与 JSON 的 C 组形态对齐）                            | API         |
| 5  | 是否需要「运行时可替换」的转换器（`std::function` 字段，运行期注入）                                                       | **第一版不做**，静态绑定函数即可；需要时再加 `CR(...)` | 功能面      |
| 6  | `YY_PACK_TEXT` 是否提供 `toDeclaration`（带类型，供代码生成器）                                                          | **提供**（代码生成是你的明确用途 2）                     | 功能面      |
| 7  | `YY_PACK_PRINT` 的输出格式                                                                                                 | 单行紧凑 `DeviceConfig{id=7, name="cam0"}`                   | 输出形态    |
| 8  | `YY_PACK_BUFFER` 的 API 形态：自由函数 `write/read` + 面向对象 `BufferWriter/Reader`                                   | **两者都给**                                             | API 面      |
| 9  | `DataStream` 文件 API 命名                                                                                                 | `saveToFile` / `loadFromFile`                              | API 面      |
| 10 | 成员数量上限                                                                                                                 | **30**（对齐现状 `YY_PACK_REFLECT`）                   | 编译期开销  |
| 11 | `YY_PACK_XML` / `YY_PACK_YAML` 本期是否实现                                                                              | **只留命名与接口位**，实现排后续                         | 工期        |
| 12 | 复合宏（将来）走「族中立语法」还是「每族一段参数」                                                                           | 倾向**族中立语法**，但必须等各族语法稳定后再定           | 未来        |
| 13 | `YY_PACK_REFLECT` 的最终去留                                                                                               | 阶段 5 **移除**，仅保留 deprecated 过渡                  | 公开 API 面 |

---

## 九、审核结论与实施结果

- [x] **方案通过**（2026-12-21）
- [x] 已按本方案实施完成

**审核意见：**按第 3 版方案实施，实施细节与计划的偏差记录于 §10。

### 9.1 实施结果

| 族 | 宏 | 头文件 | 状态 |
|---|---|---|---|
| 共享底层 | —— | `yy/yypack_fields.h` | ✅ 新增：字段描述符 / 遍历原语 / 两级宏展开基础设施 |
| TEXT | `YY_PACK_TEXT` | `yy/yypack_text.h` | ✅ 新增：`yy::text::toString` / `toDeclaration` |
| PRINT | `YY_PACK_PRINT` | `yy/yypack_print.h` | ✅ 新增：生成 `operator<<` |
| BUFFER | `YY_PACK_BUFFER` | `yy/yypack_buffer.h` | ✅ 新增：`yy::buffer::write/read`、`yy::BufferWriter/Reader` |
| STREAM | `YY_PACK_STREAM` | `yy/yypack_stream.h` | ✅ 新增：类型级声明 + `yy::DataStream` 文件 API |
| JSON | `YY_PACK_JSON` | `yy/yypack/yypack_macro.h` | ✅ 标注独立可用与 FLAG 独享；编解码机制不变 |
| 兼容层 | `YY_PACK_REFLECT` | `yy/yypack_reflect.h` | ✅ 降级为兼容层（行为不变，文档标注不再推荐） |

配套改造：

- `yy::DataStream`：新增外部内存区模式（`writeTo` / `readFrom`）、文件 API
  （`saveToFile` / `loadFromFile`）、`dataPtr()`、移动构造 / 移动赋值、
  `Status::OpenFailed`；
- BUFFER / STREAM 两族共用 `yy::DataStream` 作为底层引擎（字段编码逻辑只一份），
  元数据容器彼此独立（`BufferFields<T>` / `StreamFields<T>`）。

### 9.2 验证结果

| 范围 | 结果 |
|---|---|
| PC（GCC 13） | ✅ 54 个 Catch2 用例全绿（新增 `test_yypack_text` 11 断言 / `test_yypack_binary` 46 断言；`test_yypack_json` 新增 2 个独立性用例） |
| Win32（MinGW i686 交叉） | ✅ 编译通过 |
| Android（NDK r27d clang 交叉） | ✅ 编译通过 |
| QNX 7.1（aarch64le 交叉） | ✅ 编译通过 |

---

## 十、与计划的偏差及原因

| # | 计划 | 实际 | 原因 |
|---|---|---|---|
| 1 | BUFFER 族的 `C` 组签名为 `yy::BufferWriter&` / `yy::BufferReader&` | 统一为 `yy::DataStream&` | BUFFER 与 STREAM 共用同一底层引擎（字段编码逻辑只写一份），自定义编解码函数因此可在两族间复用；`yy::BufferWriter` / `yy::BufferReader` 仍作为面向用户的薄封装保留 |
| 2 | `toDeclaration` 输出带类型 | 只输出字段名与取值 | C++17 无反射，拿不到成员类型的可读名字；类型信息由调用方（代码生成器）自行补全 |
| 3 | `yy::structToStr` / `YY_STRUCT_STR` 转调 TEXT 族 | **保留旧实现，行为不变** | 旧 API 依赖 `YY_PACK_REFLECT` 元数据，转调会要求用户额外声明 TEXT 族，破坏兼容性；TEXT 族作为独立的新能力并存 |
| 4 | JSON 族建立独立的字段元数据层 | 未建立，编解码机制保持 xpack 原样 | JSON 组的 FLAG / 别名 / 继承 / 位域语义内嵌在生成的编解码函数中，抽取到元数据层需重写 xpack 的分组机制，风险高于收益；JSON 族「可独立使用、FLAG 独享」的目标已达成 |
| 5 | 各族支持成员级自定义转换 | ✅ 已实现 | TEXT / PRINT 用 `C(func, member)`；BUFFER / STREAM 用 `C(encFunc, decFunc, member)` |
| 6 | 复合宏 | **不做**（第 3 版已删除） | 复合宏要求参数跨族透传，与「各族自治、FLAG 独享」互斥 |
| 7 | MSVC 预处理器分支 | 保留（写法与 xpack 已验证的 L1/L2 机制同构） | 本环境无 MSVC，未能实机验证；GCC / Clang 分支已四端实测通过 |

### 10.1 实施过程中发现并修复的缺陷

**二进制族隔离缺陷（已修复）**

首版实现中，`yy::DataStream` 的类型分派按 `is_yypack_stream` → `is_yypack_buffer`
的固定顺序选择元数据，导致**同一类型同时声明 BUFFER 与 STREAM 两族时**，
`yy::buffer::write` 会误用 STREAM 族的成员列表 —— 与「各族自治」的目标相悖。

修复方式：为 `yy::DataStream` 引入**族上下文** `BinaryFamily`（`None` / `Buffer` /
`Stream`），`yy::BufferWriter` / `yy::BufferReader` 构造时固定为 `Buffer`；
分派时按当前族上下文选取对应族的元数据，**嵌套成员递归时沿用当前族上下文**，
保证嵌套结构体也用同一族的字段顺序。

同时修复了随该缺陷暴露的第二个问题：**只声明单个二进制族**的类型
（如仅 `YY_PACK_BUFFER`）在另一族的上下文下会命中不存在的元数据特化而编译失败，
现改为按族回退到自身已声明的那一族。

回归测试：`catch_test/test_yypack_binary.cpp` 的「BUFFER 与 STREAM 两族元数据独立」
用例（断言两族写出的字节布局不同且各自往返正确）。

### 10.2 已知限制

- **MSVC 分支未实机验证**：本机无 MSVC 环境，Win32 验证用的是 MinGW i686
  （GCC 预处理器，走非 MSVC 分支）。MSVC 分支的展开写法与 xpack（已在 MSVC 上
  验证）同构，但需在真实 MSVC 上回归一次；
- **嵌套类型需各自声明对应族的宏**：否则该嵌套成员会因缺少 `operator<<` /
  字段元数据而编译报错（报错信息指向渲染代码，不够直观）；
- **成员上限 30**（与 `YY_PACK_REFLECT` 现状一致）；
- **无复合宏**：多用途场景下成员列表需按族各写一遍。

---

## 十一、宏语法形态调整（已确认并实施）

> 本章是第 4 版调整：在第 3 版已实施的「按用途分族」架构之上，**再调整非 JSON 族的成员写法**。
> JSON 族保持 xpack 原生风格不变。
>
> **状态：已确认并实施**（第 11.10 节的 6 项拍板事项均按建议执行；第 12 章为随后追加的 Qt 容器扩展需求）。

### 11.1 调整缘由

第 3 版实施后，非 JSON 族沿用了「所有成员都要包一层组」的写法：

```cpp
// 第 3 版写法（啰嗦）：每个成员一个 O 组
YY_PACK_PRINT( DeviceConfig, O(id), O(name), O(channels) );
```

问题：**常规成员也要付出包一层的代价**，只为让少数特殊成员能带修饰。

调整方向（按你的意见）：

- **JSON 族保留当前 xpack 风格** —— 它的 `O / X / M / A / AF / I / B / C / E` 与
  `F(OE/EN/SL)` 是一套完整语义（空值省略、必填、别名、继承、位域、自定义编解码），
  裸写法会割裂这层语义，且与上游 xpack 保持一致便于对照；
- **非 JSON 族不引入独立 flag 概念** —— 定制函数本身就是「特殊处理」的全部表达力，
  再加一层 flag 只是重复表达；
- **非 JSON 族每族两个宏，二选一**：
  - 常规需求 → **基础宏**，成员直接列出即可；
  - 有少数特殊成员 → **MEMBER 宏**，用 `C(...)` 重定义特殊成员、`O(...)` 定义其余常规成员。

### 11.2 目标形态

#### 常规场景（不需要特殊处理）

```cpp
YY_PACK_PRINT( DeviceConfig, m1, m2, m3 );       // 成员直接列
YY_PACK_TEXT ( DeviceConfig, m1, m2, m3 );
YY_PACK_BUFFER( DeviceConfig, m1, m2, m3 );
YY_PACK_STREAM( DeviceConfig, m1, m2, m3 );
```

#### 有特殊成员（少数情况）

```cpp
YY_PACK_PRINT_MEMBER( DeviceConfig, C( fmtPrice, m1 ), O(m2, m3) );
//                                 ↑ 特殊成员用 C 重定义   ↑ 其余常规成员用 O
```

即：**MEMBER 宏是一个完整的成员声明宏**（内部 C 组 + O 组混合），与基础宏
**二选一**，不是「基础 + 补充」。

### 11.3 两个宏的关系

| | 基础宏 | MEMBER 宏 |
|---|---|---|
| 语法 | 裸成员列表 | `C(...)` / `O(...)` 组列表 |
| 成员来源 | 每个实参即一个成员名 | 每个组展开为一个或多个成员 |
| 定制能力 | 无（全部走默认规则） | `C` 组内的成员走定制函数 |
| 生成的元数据 | `<族>Fields<T>` | `<族>Fields<T>`（同一个） |
| 能否同时使用 | **不能**（同一 traits 只能特化一次） | **不能** |

**二选一的取舍**：MEMBER 宏必须把该类型的**全部成员**列出（定制的用 `C`，其余用 `O`），
换来的好处是「成员顺序即输出 / 序列化顺序」在两种写法下完全一致，且元数据只有一层，
渲染器与二进制底层**无需改动**。

### 11.4 各族语法

#### JSON 族（不变）

```cpp
YY_PACK_JSON( DeviceConfig,
              O(id, name),           // 组内可多成员（已支持）
              X(F(OE), serial),      // FLAG 组
              M(uid) );              // 必填
```

#### TEXT / PRINT 族

```cpp
// 常规
YY_PACK_TEXT( DeviceConfig, id, name, price );
YY_PACK_PRINT( DeviceConfig, id, name, price );

// 有特殊成员
YY_PACK_TEXT_MEMBER ( DeviceConfig, C( fmtPrice, price ), O(id, name) );
YY_PACK_PRINT_MEMBER( DeviceConfig, C( fmtPrice, price ), O(id, name) );
```

#### BUFFER / STREAM 族

```cpp
// 常规
YY_PACK_BUFFER( DeviceConfig, id, name, price );
YY_PACK_STREAM( DeviceConfig, id, name, price );

// 有特殊成员（该成员用自定义二进制编解码）
YY_PACK_BUFFER_MEMBER( DeviceConfig, C( encPrice, decPrice, price ), O(id, name) );
YY_PACK_STREAM_MEMBER( DeviceConfig, C( encPrice, decPrice, price ), O(id, name) );
```

### 11.5 技术可行性（为什么这样切分能成立）

**基础宏不需要组分派 → 只需单层展开，比第 3 版更简单。**

第 3 版的非 JSON 族基础宏必须走「两层展开 + 按组名分派」，因为要区分
`O(...)` / `C(...)` 等不同组。改成裸成员写法后，**基础宏的所有参数都是裸成员**，
不存在需要区分的组名，于是：

```
两层（组列表 → 组成员）    JSON 族 / MEMBER 宏仍需要
一层（成员列表）            非 JSON 族基础宏，足够
```

附带收益：裸成员写法**消除了「`GRP_xxx` was not declared」这类暴露内部宏名的
编译错误**（该错误正是上一版问题的直接体现）。

**MEMBER 宏沿用第 3 版已验证的组分派机制** —— 它仍然要区分 `C(...)` 与 `O(...)`，
复用现有两层展开代码，实现成本低。

**渲染器与二进制底层零改动** —— 第 3 版的字段元数据本来就是「字段名 + 成员指针 +
定制函数」，MEMBER 宏只是换一种方式填充它。

### 11.6 定制函数的签名（沿用第 3 版）

| 族 | 定制函数签名 |
|---|---|
| TEXT / PRINT | `std::string func( const MemberType& value, const char* fieldName )` |
| BUFFER / STREAM | `bool enc( yy::DataStream& s, const MemberType& value, const char* fieldName )`<br>`bool dec( yy::DataStream& s, MemberType& value, const char* fieldName )` |

### 11.7 约束与限制

| 约束 | 说明 |
|---|---|
| 基础宏与 MEMBER 宏**二选一** | 两者生成同一个 traits，同时使用会得到 traits 重复特化的编译错误 |
| MEMBER 宏须列全成员 | 定制的用 `C`，其余用 `O`；成员顺序即输出 / 序列化顺序 |
| 基础宏成员上限 30 | 与 `YY_PACK_REFLECT` 现状一致；单层展开，30 项足够 |
| MEMBER 宏组内成员上限 30 | 复用第 3 版的两层展开上限 |
| 嵌套类型需各自声明 | 嵌套结构体要参与该族的处理，须各自声明该族的基础宏（或 MEMBER 宏） |
| MEMBER 宏不能脱离基础宏字段集单独用 | 同上，渲染时找不到成员列表，编译期报错 |

### 11.8 与当前已实施版本的差异（重构点）

| # | 现状 | 调整后 |
|---|---|---|
| 1 | 非 JSON 族基础宏：两层展开 + 组分派，参数是 `O(...)` 组 | **单层展开**，参数即成员名（裸成员） |
| 2 | 非 JSON 族无 MEMBER 宏 | 新增 4 个 `<族>_MEMBER` 宏（`C` / `O` 组混合） |
| 3 | 字段元数据（`PackTextField` / `PackBinaryField`） | **不变** |
| 4 | 渲染器（`packRenderStruct` / `writeFields` / `readFields`） | **不变** |
| 5 | JSON 族 | **完全不变** |
| 6 | `yy::DataStream` / BUFFER / STREAM 底层 | **不变** |

即：本次调整**只动四个族的宏定义层**，元数据与渲染层零改动。

### 11.9 实施步骤

1. **TEXT / PRINT 先行**（结构最简单）：基础宏改单层展开，新增 MEMBER 宏；
2. **BUFFER / STREAM**：复用同一机制（MEMBER 宏的 `C` 组是编解码函数对）；
3. 同步 demo、单测、使用指南（现有写法 `O(id), O(name)` 需改为裸成员）；
4. 四端交叉编译验证（PC / Win32 / Android / QNX）。

### 11.10 待你确认的点

| # | 问题 | 我的建议 | 结论 |
|---|---|---|---|
| 1 | 基础宏与 MEMBER 宏**二选一**（不能同时用） | 就这样定；MEMBER 宏列全成员 | **已采纳** |
| 2 | MEMBER 宏命名：`YY_PACK_TEXT_MEMBER` / `YY_PACK_PRINT_MEMBER` / `YY_PACK_BUFFER_MEMBER` / `YY_PACK_STREAM_MEMBER` | 就用这四个（与基础宏同族前缀） | **已采纳** |
| 3 | 非 JSON 族是否引入独立 flag 概念 | **不引入** —— 定制函数已能表达任意特殊处理 | **已采纳** |
| 4 | MEMBER 宏的组形式是否统一为 `C(...)` 与 `O(...)` | 统一；JSON 族保持原样不动 | **已采纳** |
| 5 | 基础宏成员上限是否仍为 30 | 保持 30 | **已采纳** |
| 6 | 现有 `O(...)` 组写法是否保留为兼容别名 | **不保留** —— 非 JSON 族只留裸成员基础宏 + MEMBER 宏两套，避免三套语法并存 | **已采纳** |

实施结果（与 11.8 节的预期一致）：

| 计划项 | 落地情况 |
|---|---|
| 基础宏改单层展开 | ✅ `YY_PACK_TEXT` / `YY_PACK_PRINT` / `YY_PACK_BUFFER` / `YY_PACK_STREAM` 的成员参数即成员名 |
| 新增 4 个 MEMBER 宏 | ✅ `YY_PACK_TEXT_MEMBER` / `YY_PACK_PRINT_MEMBER` / `YY_PACK_BUFFER_MEMBER` / `YY_PACK_STREAM_MEMBER` |
| 字段元数据不变 | ✅ `PackTextField` / `PackBinaryField` 零改动 |
| 渲染器不变 | ✅ `packRenderStruct` / `writeFields` / `readFields` 零改动（仅因 Qt 扩展新增两条优先级分支，见第 12 章） |
| JSON 族不变 | ✅ `yypack/yypack_macro.h` 零改动 |
| 二进制底层不变 | ✅ `yy::DataStream` 的既有分支零改动（仅新增扩展分支，见第 12 章） |

新增 4 个宏时引入了一个内部实现细节：基础宏与 MEMBER 宏各自生成 traits 特化，因此把
「traits 声明」抽成族内私有宏 `<族>_DECLARE( TYPE, FIELDS )`，两个公开宏都经它落地 ——
这样 traits 特化只有一份定义，两套宏的差异仅在 `FIELDS` 的展开方式。

### 11.11 实施后验证

- PC：55 个单测全部通过（含新增 `test_yypack_container_ext`）；
- demo：`demo_yypack_text` / `demo_yypack_binary` 输出与调整前一致（字段顺序、渲染形态不变）；
- 使用指南、README（中/英）、台账同步更新；
- 交叉编译：Win32 / Android / QNX 三端通过（MSVC 预处理器分支仍未实机验证，见第十章）。

---
---

## 十二、Qt 容器扩展（已确认并实施）

> 本章是第 4 版调整之后追加的需求：**增加一组宏，方便对 Qt 容器做扩展**。

### 12.1 需求与约束

需求：让 Qt 的类容器（`QList` / `QMap` / `QString` / `QByteArray` 等）能像 STL 容器一样，
直接作为结构体成员被各用途族序列化。

约束：

1. **yytools 不依赖 Qt**。库本身不引入任何 Qt 头文件，也不得因用户使用 Qt 而引入依赖；
2. **不影响既有行为**。STL 容器的字节布局必须**逐字节不变**（`vector<bool>` 的位压缩特例尤其不能丢）；
3. **与族的元数据体系一致**。扩展应作用于所有需要「按值编解码 / 渲染」的族，而不是只补二进制族；
4. **用法要短**。用户不该为了接一个 `QList` 去写几十行适配代码。

### 12.2 方案：trait 特化 + 四个语义宏

在 `yy/yypack_fields.h` 中新增四个**扩展点 trait**（主模板均为 `std::false_type`）：

| trait | 语义 | 判定对象 |
|---|---|---|
| `IsPackSequence<T>` | 序列容器 | uint32 元素数 + 逐元素 |
| `IsPackAssoc<T>` | 关联容器 | uint32 元素数 + 逐 kv 对（先键后值） |
| `IsPackText<T>` | 文本容器 | uint32 字节长度 + 字节内容 |
| `IsPackBytes<T>` | 字节容器 | uint32 字节长度 + 原始字节 |

配套两个转换器（可被宏一并特化）：

- `PackTextCodec<T>`：`toBytes(const T&) -> std::string` / `fromBytes(const std::string&, T&)`；
- `PackBytesCodec<T>`：同上，默认实现走 `data()` / `size()` / `resize()` + `memcpy`。

对外暴露四个宏（**在全局命名空间调用**）：

```cpp
YY_PACK_AS_SEQUENCE( TYPE );                                   // 序列容器
YY_PACK_AS_ASSOC( TYPE );                                      // 关联容器
YY_PACK_AS_TEXT( TYPE, TO_EXPR, FROM_EXPR );                   // 文本容器
YY_PACK_AS_BYTES( TYPE, TO_EXPR, FROM_EXPR );                  // 字节容器
```

宏内部用 `template <typename... A>` 偏特化 `TYPE<A...>`（纯包展开），
**兼容 Qt6 的多模板参数写法**（如 `QList<T>` / `QMap<K, V>`），且宏本身不含任何第三方符号。

> **实现注记**：偏特化必须写成 `TYPE<A...>` 而**不能**写成 `TYPE<T, A...>`。
> 后者在 GCC 下可用，但 clang 会判为「模板实参过多」（`too many template arguments`）而拒绝 ——
> 这是 Android 交叉编译时实测发现的。改成纯包展开后，GCC / clang 均通过。

Qt 用法：

```cpp
#include <QByteArray>
#include <QList>
#include <QMap>
#include <QString>
#include "yy/yypack_fields.h"

YY_PACK_AS_SEQUENCE( QList );
YY_PACK_AS_ASSOC( QMap );
YY_PACK_AS_TEXT( QString,
                 v.toUtf8().toStdString(),
                 v = QString::fromUtf8( s.c_str() ) );
YY_PACK_AS_BYTES( QByteArray,
                  std::string( v.constData(), v.size() ),
                  v = QByteArray( s.data(), static_cast<int>( s.size() ) ) );
```

### 12.3 落地位置（关键：新增分支，不合并既有分支）

`yy::DataStream` 的 `write` / `read` 是 `if constexpr` 长链。为保证 STL 容器行为
**逐字节不变**，四个扩展分支**必须新增而非合并**到既有 `IsStdVector` 等分支里：

- 合并会迫使 `IsStdVector` 分支同时承担 `vector<bool>` 的位压缩特例与类容器的语义，
  容易在后续演进中互相干扰；
- 新增分支放在**所有 STL 容器分支之后**、二进制族结构体分支之前：即便用户误把
  `std::vector` 声明成序列容器，STL 分支仍优先，既有行为不变。

序列容器的**读回**需要「追加元素」接口，用 traits 探测两种风格：

- 有 `push_back(value_type)` → 用它（STL 风格）；
- 否则有 `append(value_type)` → 用它（Qt 风格）。

两者都没有则编译报错（不静默降级）。

### 12.4 渲染层的优先级（TEXT / PRINT）

TEXT / PRINT 的渲染器原本用 `IsPackContainer`（有无 `begin()` / `end()`）判定容器。
`QString` 有 `begin()` / `end()`，会被**逐字符展开** —— 这不是想要的结果。

因此渲染器新增两条**优先级更高**的分支：

```
IsPackText  → 按字符串输出（带引号，与 std::string 一致）
IsPackBytes → 按原始字节输出
```

且必须排在 `IsPackContainer` 之前。

### 12.5 四个族的生效范围

| 族 | 序列 | 关联 | 文本 | 字节 |
|---|---|---|---|---|
| TEXT / PRINT | 按集合展开 | 按 kv 展开 | 整体字符串 | 原始字节 |
| BUFFER / STREAM | uint32 长度 + 逐元素 | uint32 长度 + 逐对 | uint32 长度 + 字节 | uint32 长度 + 字节 |
| JSON | 不受影响（xpack 自有容器体系，见下） | — | — | — |

JSON 族**不接入**本次扩展：xpack 有自己的容器识别机制（`xpack::is_container` 体系），
改动会牵动 JSON 编解码内核，风险高于收益。JSON 族接 Qt 容器需另行设计（见 12.7）。

### 12.6 验证方式

yytools 不依赖 Qt，因此**用形态等价的模拟类型**验证扩展机制本身：

- `SimList<T>`：只有 `append`、没有 `push_back`（验证 Qt 风格追加路径）；
- `SimMap<K, V>`：元素是 `std::pair`，`insert(k, v)`；
- `SimText` / `SimBytes`：分别走文本 / 字节转换器。

新增单测 `catch_test/test_yypack_container_ext.cpp`（5 个用例）覆盖：

1. 四个 trait 的标记正确，且 STL 容器不受影响；
2. BUFFER 族往返；
3. STREAM 族往返；
4. TEXT 族按文本 / 字节形态渲染（`QString` 不会被逐字符展开）；
5. STL 容器的字节布局不变（`vector<int>{1,2,3}` 仍是 `4 + 3*4` 字节）。

### 12.7 已知限制

1. **JSON 族未接入**（见 12.5）；
2. **MSVC 预处理器分支未实机验证**（本机无 MSVC，Win32 验证走的是 MinGW/GCC 分支）；
3. **关联容器的键类型须可默认构造**（读回时先构造再插入）；
4. **`QSet` 的迭代顺序不保证稳定**，若用 `YY_PACK_AS_SEQUENCE(QSet)` 声明，
   写入顺序与读回顺序可能不一致 —— 有序性要求高时应改用 `QList`；
5. **宏必须在全局命名空间调用**，`TYPE` 必须已被声明；
6. **偏特化写作 `TYPE<A...>`**（纯包展开），不可写作 `TYPE<T, A...>` —— 后者被 clang 拒绝
   （`too many template arguments`），已在 Android 交叉编译中实测确认。

---

## 附：现状用法一览（供对照）

```cpp
// 现状：JSON（必须两行，且第二行只能写「差异」）
YY_PACK_REFLECT( DeviceConfig, id, name, channels );
YY_PACK_JSON( DeviceConfig, X(F(OE), name), X(F(SL), channels) );

// 现状：字符串（只能靠 REFLECT）
YY_PACK_REFLECT( DeviceConfig, id, name, channels );
std::string txt;  YY_STRUCT_STR( cfg, txt );

// 现状：打印（无类型级宏，第三方结构体无法直接打印）
std::cout << cfg;

// 现状：二进制流（只能靠 REFLECT）
YY_PACK_REFLECT( DeviceConfig, id, name, channels );
yy::DataStream ds;  ds << cfg;

// 现状：内存区定点读写 —— 不存在
// 现状：JSON 之外的自定义转换 —— 不存在
```
