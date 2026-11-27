#ifndef SERIALIZE_H
#define SERIALIZE_H

#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#ifdef SERIALIZE_CPP03
#    include <algorithm>
#endif

//=============================================================================
// 编译器版本与 C++ 标准版本自动检测
//=============================================================================
// 优先级: 手动宏 > 自动检测
//   SERIALIZE_CPP03       - 强制使用 C++03 兼容模式
//   SERIALIZE_CPP14       - 强制使用 C++14 模式
//   SERIALIZE_CPP17       - 强制使用 C++17 模式
//   SERIALIZE_CPP20       - 强制使用 C++20 模式
//
// 自动检测策略:
//   1. 检测 MSVC 版本: _MSC_VER < 1700 视为 MSVC2010 (C++11 不完整)
//   2. 检测 __cplusplus 宏判断 C++ 标准版本
//   3. 检测 __cpp_* 特性宏做更精细的判断

#if !defined(SERIALIZE_CPP03) && !defined(SERIALIZE_CPP14) && !defined(SERIALIZE_CPP17) && \
    !defined(SERIALIZE_CPP20)

// -- 自动检测 MSVC2010 (C++11 不完整) --
#    if defined(_MSC_VER) && _MSC_VER < 1700
#        define SERIALIZE_MSVC2010 1
#        define SERIALIZE_CPP03 1
#    endif

// -- 检测 C++20 特性 --
#    if !defined(SERIALIZE_CPP03) && !defined(SERIALIZE_CPP14) && !defined(SERIALIZE_CPP17)
// __cpp_concepts 是 C++20 concepts 的指示宏
#        if (defined(__cpp_concepts) && __cpp_concepts >= 201907L) || \
            (defined(_MSVC_LANG) && _MSVC_LANG >= 202002L) ||         \
            (defined(__cplusplus) && __cplusplus >= 202002L)
#            define SERIALIZE_CPP20 1
#        endif
#    endif

// -- 检测 C++17 特性 --
#    if !defined(SERIALIZE_CPP03) && !defined(SERIALIZE_CPP14) && !defined(SERIALIZE_CPP17) && \
        !defined(SERIALIZE_CPP20)
#        if (defined(__cpp_if_constexpr) && __cpp_if_constexpr >= 201606L) || \
            (defined(_MSVC_LANG) && _MSVC_LANG >= 201703L) ||                 \
            (defined(__cplusplus) && __cplusplus >= 201703L)
#            define SERIALIZE_CPP17 1
#        endif
#    endif

// -- 检测 C++14 特性 --
#    if !defined(SERIALIZE_CPP03) && !defined(SERIALIZE_CPP14) && !defined(SERIALIZE_CPP17) && \
        !defined(SERIALIZE_CPP20)
#        if (defined(__cpp_generic_lambdas) && __cpp_generic_lambdas >= 201304L) || \
            (defined(_MSVC_LANG) && _MSVC_LANG >= 201402L) ||                       \
            (defined(__cplusplus) && __cplusplus >= 201402L)
#            define SERIALIZE_CPP14 1
#        endif
#    endif

// -- 兜底: 如果都不满足，则视为 C++11 (已包含基础支持) --
#    if !defined(SERIALIZE_CPP03) && !defined(SERIALIZE_CPP14) && !defined(SERIALIZE_CPP17) && \
        !defined(SERIALIZE_CPP20)
// C++11 是默认基线，不需要额外宏
#    endif

#endif  // !手动指定版本

//=============================================================================
// C++20 额外头文件
//=============================================================================
#if defined(SERIALIZE_CPP20)
#    include <concepts>
#    include <span>
#    include <type_traits>
#endif

//=============================================================================
// C++17 额外头文件与工具
//=============================================================================
#if defined(SERIALIZE_CPP17) && !defined(SERIALIZE_CPP20)
#    include <type_traits>
#endif

//=============================================================================
// 版本相关的宏与类型别名
//=============================================================================

// -- C++20: 前置声明 (concepts 需要引用 serializer/deserializer) --
#if defined(SERIALIZE_CPP20)
namespace serialize {
class serializer;
class deserializer;

namespace detail {

// concept: 可平凡拷贝的类型 (可直接 memcpy)
template <typename T>
concept trivially_serializable = std::is_trivially_copyable_v<T>;

// concept: 有 serialize/deserialize 成员函数的类型
template <typename T>
concept has_member_serialize = requires(const T& obj, serializer& ser) {
    { obj.serialize(ser) } -> std::same_as<void>;
};

template <typename T>
concept has_member_deserialize = requires(T& obj, deserializer& deser) {
    { obj.deserialize(deser) } -> std::same_as<bool>;
};

template <typename T>
concept user_serializable = has_member_serialize<T> && has_member_deserialize<T>;

// -- C++20: concept dispatch 函数声明 (实现在 serializer/deserializer 定义之后)
// --

// serialize 分发: 优先匹配 user_serializable, 否则走 trivially_serializable
template <typename T>
void serialize_dispatch(serializer& ser, const T& obj)
    requires user_serializable<T>;

template <typename T>
void serialize_dispatch(serializer& ser, const T& obj)
    requires(!user_serializable<T> && trivially_serializable<T>);

// deserialize 分发
template <typename T>
bool deserialize_dispatch(deserializer& deser, T& obj)
    requires user_serializable<T>;

template <typename T>
bool deserialize_dispatch(deserializer& deser, T& obj)
    requires(!user_serializable<T> && trivially_serializable<T>);

}  // namespace detail
}  // namespace serialize

#endif  // SERIALIZE_CPP20

// -- C++17: if constexpr 辅助 (也可在 C++20 中使用) --
#if defined(SERIALIZE_CPP17) || defined(SERIALIZE_CPP20)
#    define SERIALIZE_IF_CONSTEXPR if constexpr
#else
#    define SERIALIZE_IF_CONSTEXPR if
#endif

// 压缩算法接口
#ifdef SERIALIZE_COMPRESS
namespace serialize {
inline size_t compress(const char* src, size_t src_len, char* dst, size_t dst_len)
{
    if (src_len == 0 || dst_len < src_len) {
        return 0;
    }
    size_t pos = 0;
    size_t i = 0;
    while (i < src_len) {
        char c = src[i];
        size_t count = 1;
        while (i + count < src_len && src[i + count] == c && count < 255) {
            count++;
        }
        if (pos + 2 > dst_len) {
            return 0;
        }
        dst[pos++] = static_cast<char>(count);
        dst[pos++] = c;
        i += count;
    }
    return pos;
}

inline size_t decompress(const char* src, size_t src_len, char* dst, size_t dst_len)
{
    if (src_len == 0) {
        return 0;
    }
    size_t pos = 0;
    size_t i = 0;
    while (i < src_len) {
        size_t count = static_cast<unsigned char>(src[i++]);
        char c = src[i++];
        if (pos + count > dst_len) {
            return 0;
        }
        for (size_t j = 0; j < count; j++) {
            dst[pos++] = c;
        }
    }
    return pos;
}
}  // namespace serialize
#endif

// 序列化缓冲区
namespace serialize {
class buffer
{
public:
    buffer()
        : data_(nullptr)
        , size_(0)
        , capacity_(0)
    {
    }

    ~buffer() { clear(); }

    buffer(const buffer& other)
        : data_(nullptr)
        , size_(0)
        , capacity_(0)
    {
        assign(other.data_, other.size_);
    }

    buffer& operator=(const buffer& other)
    {
        if (this != &other) {
            assign(other.data_, other.size_);
        }
        return *this;
    }

#ifdef SERIALIZE_CPP03
    buffer(buffer& other)
        : data_(nullptr)
        , size_(0)
        , capacity_(0)
    {
        swap(*this, other);
    }

    buffer& operator=(buffer& other)
    {
        swap(*this, other);
        return *this;
    }

    static void swap(buffer& a, buffer& b)
    {
        char* temp_data = a.data_;
        size_t temp_size = a.size_;
        size_t temp_capacity = a.capacity_;
        a.data_ = b.data_;
        a.size_ = b.size_;
        a.capacity_ = b.capacity_;
        b.data_ = temp_data;
        b.size_ = temp_size;
        b.capacity_ = temp_capacity;
    }
#else
    buffer(buffer&& other) noexcept
        : data_(other.data_)
        , size_(other.size_)
        , capacity_(other.capacity_)
    {
        other.data_ = nullptr;
        other.size_ = 0;
        other.capacity_ = 0;
    }

    buffer& operator=(buffer&& other) noexcept
    {
        if (this != &other) {
            clear();
            data_ = other.data_;
            size_ = other.size_;
            capacity_ = other.capacity_;
            other.data_ = nullptr;
            other.size_ = 0;
            other.capacity_ = 0;
        }
        return *this;
    }
#endif

    void clear()
    {
        if (data_) {
            std::free(data_);
            data_ = nullptr;
        }
        size_ = 0;
        capacity_ = 0;
    }

    void reserve(size_t new_capacity)
    {
        if (new_capacity > capacity_) {
            char* new_data = static_cast<char*>(std::realloc(data_, new_capacity));
            if (new_data) {
                data_ = new_data;
                capacity_ = new_capacity;
            }
        }
    }

    void append(const char* src, size_t len)
    {
        if (size_ + len > capacity_) {
            reserve((size_ + len) * 2);
        }
        std::memcpy(data_ + size_, src, len);
        size_ += len;
    }

    void append(const std::string& str) { append(str.c_str(), str.size()); }

    template <typename T>
    void append(const T& value)
    {
        append(reinterpret_cast<const char*>(&value), sizeof(T));
    }

    const char* data() const { return data_; }

    size_t size() const { return size_; }

    size_t capacity() const { return capacity_; }

private:
    void assign(const char* src, size_t len)
    {
        clear();
        if (len > 0) {
            reserve(len);
            std::memcpy(data_, src, len);
            size_ = len;
        }
    }

    char* data_;
    size_t size_;
    size_t capacity_;
};
}  // namespace serialize

// 序列化器基类
namespace serialize {
class serializer
{
public:
    virtual ~serializer() {}

    //---------------------------------------------------------------------
    // 通用模板 (全版本): 默认实现为平凡拷贝 + 允许通过特化注入自定义行为
    // C++20: 内部通过 concepts dispatch 自动选择路径
    // C++17-: 直接 memcpy
    //---------------------------------------------------------------------
    template <typename T>
    void serialize(const T& value)
    {
#if defined(SERIALIZE_CPP20)
        // C++20: 通过 concept dispatch 选择实现
        detail::serialize_dispatch(*this, value);
#else
        // C++17-: 默认平凡拷贝
        buf_.append(value);
#endif
    }

#if defined(SERIALIZE_CPP20)
    // 内部辅助: 直接追加原始数据 (供 concepts dispatch 使用)
    void append_raw(const void* data, size_t len)
    {
        buf_.append(static_cast<const char*>(data), len);
    }

    template <typename T>
    void append_raw(const T& value)
    {
        buf_.append(value);
    }
#endif

    // -- string 序列化 --
    void serialize(const std::string& str)
    {
        size_t len = str.size();
        serialize(len);
        buf_.append(str);
    }

    // -- vector 序列化 --
    template <typename T>
    void serialize(const std::vector<T>& vec)
    {
        size_t size = vec.size();
        serialize(size);
        for (size_t i = 0; i < size; i++) {
            serialize(vec[i]);
        }
    }

    // -- map 序列化 (根据版本使用不同的迭代方式) --
    template <typename K, typename V>
    void serialize(const std::map<K, V>& mp)
    {
        size_t size = mp.size();
        serialize(size);
#if defined(SERIALIZE_CPP03) || defined(SERIALIZE_MSVC2010)
        for (typename std::map<K, V>::const_iterator it = mp.begin(); it != mp.end(); ++it) {
            serialize(it->first);
            serialize(it->second);
        }
#else
        for (const auto& pair : mp) {
            serialize(pair.first);
            serialize(pair.second);
        }
#endif
    }

    buffer& get_buffer() { return buf_; }

    const buffer& get_buffer() const { return buf_; }

protected:
    buffer buf_;
};

class deserializer
{
public:
    deserializer(const char* data, size_t size)
        : data_(data)
        , size_(size)
        , pos_(0)
    {
    }

    //---------------------------------------------------------------------
    // 通用模板 (全版本): 默认实现为平凡拷贝 + 允许通过特化注入自定义行为
    // C++20: 内部通过 concepts dispatch 自动选择路径
    // C++17-: 直接 memcpy
    //---------------------------------------------------------------------
    template <typename T>
    bool deserialize(T& value)
    {
#if defined(SERIALIZE_CPP20)
        // C++20: 通过 concept dispatch 选择实现
        return detail::deserialize_dispatch(*this, value);
#else
        // C++17-: 默认平凡拷贝
        if (pos_ + sizeof(T) > size_) {
            return false;
        }
        std::memcpy(&value, data_ + pos_, sizeof(T));
        pos_ += sizeof(T);
        return true;
#endif
    }

#if defined(SERIALIZE_CPP20)
    // 内部辅助: 直接读取原始数据 (供 concepts dispatch 使用)
    bool read_raw(void* dst, size_t len)
    {
        if (pos_ + len > size_) {
            return false;
        }
        std::memcpy(dst, data_ + pos_, len);
        pos_ += len;
        return true;
    }
#endif

    bool deserialize(std::string& str)
    {
        size_t len;
        if (!deserialize(len)) {
            return false;
        }
        if (pos_ + len > size_) {
            return false;
        }
        str.assign(data_ + pos_, len);
        pos_ += len;
        return true;
    }

    template <typename T>
    bool deserialize(std::vector<T>& vec)
    {
        size_t size;
        if (!deserialize(size)) {
            return false;
        }
        vec.resize(size);
        for (size_t i = 0; i < size; i++) {
            if (!deserialize(vec[i])) {
                return false;
            }
        }
        return true;
    }

    template <typename K, typename V>
    bool deserialize(std::map<K, V>& mp)
    {
        size_t size;
        if (!deserialize(size)) {
            return false;
        }
        mp.clear();
        for (size_t i = 0; i < size; i++) {
            K key;
            V value;
            if (!deserialize(key) || !deserialize(value)) {
                return false;
            }
            mp[key] = value;
        }
        return true;
    }

    size_t position() const { return pos_; }

    size_t remaining() const { return size_ - pos_; }

protected:
    const char* data_;
    size_t size_;
    size_t pos_;
};

//=============================================================================
// C++20: concept dispatch 函数实现
// (必须在 serializer 和 deserializer 完整定义之后)
//=============================================================================
#if defined(SERIALIZE_CPP20)
namespace detail {

// -- serialize 分发 --
template <typename T>
void serialize_dispatch(serializer& ser, const T& obj)
    requires user_serializable<T>
{
    obj.serialize(ser);
}

template <typename T>
void serialize_dispatch(serializer& ser, const T& obj)
    requires(!user_serializable<T> && trivially_serializable<T>)
{
    ser.append_raw(obj);
}

// -- deserialize 分发 --
template <typename T>
bool deserialize_dispatch(deserializer& deser, T& obj)
    requires user_serializable<T>
{
    return obj.deserialize(deser);
}

template <typename T>
bool deserialize_dispatch(deserializer& deser, T& obj)
    requires(!user_serializable<T> && trivially_serializable<T>)
{
    return deser.read_raw(&obj, sizeof(T));
}

}  // namespace detail
#endif  // SERIALIZE_CPP20

// 通用序列化接口
template <typename T>
void pack(serializer& ser, const T& obj)
{
    ser.serialize(obj);
}

template <typename T>
bool unpack(deserializer& deser, T& obj)
{
    return deser.deserialize(obj);
}

//=============================================================================
// 高级便捷 API
//=============================================================================

// -- 序列化到 std::vector --
template <typename T>
bool serialize_to_vector(const T& obj, std::vector<char>& out)
{
    try {
        serializer ser;
        ser.serialize(obj);
        const buffer& buf = ser.get_buffer();
        out.resize(buf.size());
        std::memcpy(out.data(), buf.data(), buf.size());
        return true;
    } catch (...) {
        return false;
    }
}

// -- 从 std::vector 反序列化 --
template <typename T>
bool deserialize_from_vector(T& obj, const std::vector<char>& in)
{
    if (in.empty()) {
        return false;
    }
    deserializer deser(in.data(), in.size());
    return deser.deserialize(obj);
}

//=============================================================================
// C++20: 基于 std::span 的零拷贝 API
//=============================================================================
#if defined(SERIALIZE_CPP20)

// -- 序列化到 std::span<char> (零拷贝视图) --
template <typename T>
bool serialize_to_span(const T& obj, std::span<char> out, size_t& out_size)
{
    try {
        serializer ser;
        ser.serialize(obj);
        const buffer& buf = ser.get_buffer();
        out_size = buf.size();

        if (out.size() < out_size) {
            return false;
        }

        std::memcpy(out.data(), buf.data(), out_size);
        return true;
    } catch (...) {
        return false;
    }
}

// -- 从 std::span<const char> 反序列化 (零拷贝视图) --
template <typename T>
bool deserialize_from_span(T& obj, std::span<const char> in)
{
    if (in.empty()) {
        return false;
    }
    deserializer deser(in.data(), in.size());
    return deser.deserialize(obj);
}

// -- 序列化 std::vector<T> 到 std::span --
template <typename T>
bool serialize_vector_to_span(const std::vector<T>& vec, std::span<char> out, size_t& out_size)
{
    try {
        serializer ser;
        ser.serialize(vec);
        const buffer& buf = ser.get_buffer();
        out_size = buf.size();

        if (out.size() < out_size) {
            return false;
        }

        std::memcpy(out.data(), buf.data(), out_size);
        return true;
    } catch (...) {
        return false;
    }
}

// -- 从 std::span<const char> 反序列化 std::vector<T> --
template <typename T>
bool deserialize_span_to_vector(std::vector<T>& vec, std::span<const char> in)
{
    if (in.empty()) {
        return false;
    }
    deserializer deser(in.data(), in.size());
    return deser.deserialize(vec);
}

#endif  // SERIALIZE_CPP20

//=============================================================================
// 传统指针+大小 API (全版本通用)
//=============================================================================

// -- 序列化到外部 buffer --
template <typename T>
bool serialize_to_buffer(const T& obj, char* buf, size_t buf_size, size_t& out_size)
{
    try {
        serializer ser;
        ser.serialize(obj);
        const buffer& src_buf = ser.get_buffer();
        out_size = src_buf.size();

        if (buf_size < out_size) {
            return false;
        }

        std::memcpy(buf, src_buf.data(), out_size);
        return true;
    } catch (...) {
        return false;
    }
}

// -- 从外部 buffer 反序列化 --
template <typename T>
bool deserialize_from_buffer(T& obj, const char* buf, size_t buf_size)
{
    if (buf == nullptr || buf_size == 0) {
        return false;
    }
    deserializer deser(buf, buf_size);
    return deser.deserialize(obj);
}

// -- 序列化 std::vector 到外部 buffer --
template <typename T>
bool serialize_vector_to_buffer(const std::vector<T>& vec, char* buf, size_t buf_size,
                                size_t& out_size)
{
    try {
        serializer ser;
        ser.serialize(vec);
        const buffer& src_buf = ser.get_buffer();
        out_size = src_buf.size();

        if (buf_size < out_size) {
            return false;
        }

        std::memcpy(buf, src_buf.data(), out_size);
        return true;
    } catch (...) {
        return false;
    }
}

// -- 从外部 buffer 反序列化 std::vector --
template <typename T>
bool deserialize_buffer_to_vector(std::vector<T>& vec, const char* buf, size_t buf_size)
{
    if (buf == nullptr || buf_size == 0) {
        return false;
    }
    deserializer deser(buf, buf_size);
    return deser.deserialize(vec);
}

//=============================================================================
// 简化版 write/read API (直接使用，无需创建对象)
//=============================================================================

// -- vector<char> 版本 --
template <typename T>
bool write(const T& obj, std::vector<char>& out)
{
    return serialize_to_vector(obj, out);
}

template <typename T>
bool read(T& obj, const std::vector<char>& in)
{
    return deserialize_from_vector(obj, in);
}

// -- 指针+大小版本 --
template <typename T>
bool write(const T& obj, char* buf, size_t buf_size, size_t& out_size)
{
    return serialize_to_buffer(obj, buf, buf_size, out_size);
}

template <typename T>
bool read(T& obj, const char* buf, size_t buf_size)
{
    return deserialize_from_buffer(obj, buf, buf_size);
}

// -- vector 指针+大小版本 --
template <typename T>
bool write(const std::vector<T>& vec, char* buf, size_t buf_size, size_t& out_size)
{
    return serialize_vector_to_buffer(vec, buf, buf_size, out_size);
}

template <typename T>
bool read(std::vector<T>& vec, const char* buf, size_t buf_size)
{
    return deserialize_buffer_to_vector(vec, buf, buf_size);
}

//=============================================================================
// C++20: std::span 版本的 write/read
//=============================================================================
#if defined(SERIALIZE_CPP20)

template <typename T>
bool write(const T& obj, std::span<char> out, size_t& out_size)
{
    return serialize_to_span(obj, out, out_size);
}

template <typename T>
bool read(T& obj, std::span<const char> in)
{
    return deserialize_from_span(obj, in);
}

template <typename T>
bool write(const std::vector<T>& vec, std::span<char> out, size_t& out_size)
{
    return serialize_vector_to_span(vec, out, out_size);
}

template <typename T>
bool read(std::vector<T>& vec, std::span<const char> in)
{
    return deserialize_span_to_vector(vec, in);
}

#endif  // SERIALIZE_CPP20

//=============================================================================
// 获取序列化大小
//=============================================================================
template <typename T>
size_t size_of(const T& obj)
{
    try {
        serializer ser;
        ser.serialize(obj);
        return ser.get_buffer().size();
    } catch (...) {
        return 0;
    }
}

template <typename T>
size_t size_of(const std::vector<T>& vec)
{
    try {
        serializer ser;
        ser.serialize(vec);
        return ser.get_buffer().size();
    } catch (...) {
        return 0;
    }
}
}  // namespace serialize

namespace serialize {
class pack
{
public:
    pack()
        : compressed_(false)
        , original_size_(0)
    {
    }

    buffer& data() { return buf_; }

    const buffer& data() const { return buf_; }

    bool is_compressed() const { return compressed_; }

    void to_buffer(buffer& out) const
    {
        out.append(compressed_);
        if (compressed_) {
            size_t orig_size = original_size_;
            out.append(orig_size);
        }
        out.append(buf_.data(), buf_.size());
    }

    bool from_buffer(const buffer& in)
    {
        if (in.size() < 1) {
            return false;
        }

        compressed_ = static_cast<bool>(in.data()[0]);
        size_t pos = 1;

        if (compressed_) {
            if (pos + sizeof(size_t) > in.size()) {
                return false;
            }
            std::memcpy(&original_size_, in.data() + pos, sizeof(size_t));
            pos += sizeof(size_t);
        }

        buf_.clear();
        buf_.append(in.data() + pos, in.size() - pos);
        return true;
    }

    bool compress_data()
    {
#ifdef SERIALIZE_COMPRESS
        if (compressed_) {
            return true;
        }

        original_size_ = buf_.size();
        if (original_size_ == 0) {
            return true;
        }

        buffer compressed_buf;
        compressed_buf.reserve(buf_.size());

        size_t compressed_size =
            compress(buf_.data(), buf_.size(), compressed_buf.data(), compressed_buf.capacity());
        if (compressed_size == 0) {
            return false;
        }

        buffer temp;
        temp.append(compressed_buf.data(), compressed_size);
        buf_.swap(temp);
        compressed_ = true;
        return true;
#else
        (void)compressed_;
        return false;
#endif
    }

    bool decompress_data()
    {
#ifdef SERIALIZE_COMPRESS
        if (!compressed_) {
            return true;
        }

        buffer decompressed_buf;
        decompressed_buf.reserve(original_size_);

        size_t decompressed_size = decompress(buf_.data(), buf_.size(), decompressed_buf.data(),
                                              decompressed_buf.capacity());
        if (decompressed_size == 0 || decompressed_size != original_size_) {
            return false;
        }

        buffer temp;
        temp.append(decompressed_buf.data(), decompressed_size);
        buf_.swap(temp);
        compressed_ = false;
        return true;
#else
        (void)compressed_;
        return false;
#endif
    }

protected:
    buffer buf_;
    bool compressed_;
    size_t original_size_;
};
}  // namespace serialize

#define SERIALIZE_MEMBER(ser, obj, member) ser.serialize((obj).member)
#define DESERIALIZE_MEMBER(deser, obj, member) deser.deserialize((obj).member)

#define SERIALIZE_STRUCT(ser, obj) \
    do {                           \
        SERIALIZE_BODY(ser, obj)   \
    } while (0)

#define DESERIALIZE_STRUCT(deser, obj) \
    do {                               \
        DESERIALIZE_BODY(deser, obj)   \
    } while (0)

#define SERIALIZE_BEGIN(name) \
    struct name               \
    {
#define SERIALIZE_END(name)                          \
    void serialize(serialize::serializer& ser) const \
    {                                                \
        SERIALIZE_BODY(ser, *this);                  \
    }                                                \
    bool deserialize(serialize::deserializer& deser) \
    {                                                \
        return DESERIALIZE_BODY_RET(deser, *this);   \
    }                                                \
    }                                                \
    ;

#define SERIALIZE_MEM(type, name) type name;
#define SERIALIZE_MEM_BODY(name) SERIALIZE_MEMBER(ser, obj, name);
#define DESERIALIZE_MEM_BODY(name)               \
    if (!DESERIALIZE_MEMBER(deser, obj, name)) { \
        return false;                            \
    }

#define SERIALIZE_BODY(ser, obj)
#define DESERIALIZE_BODY(deser, obj)
#define DESERIALIZE_BODY_RET(deser, obj) (true)

//=============================================================================
// 外部序列化宏定义，支持在结构体外部声明序列化
//
// 通过模板全特化实现，全版本统一 (C++03 ~ C++20)。
// C++20 下全特化优先于 concepts dispatch，成员递归调用仍走 dispatch。
//
// 提供两种风格:
//   XSER_OUT( Type, member1, member2, ... )  — 自动适配任意数量成员
//   _SERIALIZE / _SERIALIZE2 / ...            — 兼容旧写法，内部委托给 XSER_OUT
//=============================================================================

//---------------------------------------------------------------------
// 循环宏展开基础设施: 支持最多 32 个成员
// 采用 xpack 风格的 "展开宏 → 参数消费" 模式，兼容 MSVC 预处理器
// 原理: 先将成员列表打包为一个逗号表达式传给展开宏，由展开宏内部消费
//---------------------------------------------------------------------

//---------------------------------------------------------------------
// 外部序列化宏: XSER_OUT(Type, member1, member2, ...)
//
// 使用参数计数自动选择对应的展开宏，兼容所有编译器 (MSVC/GCC/Clang)。
// 原理: 将 __VA_ARGS__ 与逆序数字序列拼接，从序列中取第 N 个值得到参数个数。
//       通过 MSVC 兼容的 EXPAND 技巧确保正确展开。
//---------------------------------------------------------------------

// 参数计数: N 个参数 + 逆序序列 → 第 N 个位置的值恰好是 N
#define XS_NARG(...)                                                                              \
    XS_NARG_(__VA_ARGS__, 32, 31, 30, 29, 28, 27, 26, 25, 24, 23, 22, 21, 20, 19, 18, 17, 16, 15, \
             14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0)
#define XS_NARG_(...) XS_ARG_N(__VA_ARGS__)
#define XS_ARG_N(_1, _2, _3, _4, _5, _6, _7, _8, _9, _10, _11, _12, _13, _14, _15, _16, _17, _18, \
                 _19, _20, _21, _22, _23, _24, _25, _26, _27, _28, _29, _30, _31, _32, N, ...)    \
    N

// XS_CONCAT: 宏拼接
#define XS_CONCAT(a, b) XS_CONCAT_(a, b)
#define XS_CONCAT_(a, b) a##b

// 强制 MSVC 展开 __VA_ARGS__
#define XS_EXPAND(...) __VA_ARGS__

// XSER_OUT_SER / XSER_OUT_DESER: 展开 N 个成员的序列化/反序列化代码
// 通过 XS_EXPAND + 中间宏确保 MSVC 正确展开
#define XSER_OUT_SER(N, Type, ...) XS_CONCAT(XS_SER_, N)(__VA_ARGS__)
#define XSER_OUT_DESER(N, Type, ...) XS_CONCAT(XS_DESER_, N)(__VA_ARGS__)

// XSER_OUT: 自动计数 → 调度
// 两层间接调用，确保 MSVC 先展开 XS_NARG 再传给 XSER_OUT_SER/DESER
#define XSER_OUT(Type, ...) XSER_OUT_IMPL(XS_NARG(__VA_ARGS__), Type, __VA_ARGS__)
#define XSER_OUT_IMPL(N, Type, ...)                        \
    template <>                                            \
    void serialize::serializer::serialize(const Type& obj) \
    {                                                      \
        XS_EXPAND(XSER_OUT_SER(N, Type, __VA_ARGS__))      \
    }                                                      \
    template <>                                            \
    bool serialize::deserializer::deserialize(Type& obj)   \
    {                                                      \
        XS_EXPAND(XSER_OUT_DESER(N, Type, __VA_ARGS__))    \
        return true;                                       \
    }

//---------------------------------------------------------------------
// 预定义的 1~32 成员展开宏 (XS_SER_N / XS_DESER_N)
//---------------------------------------------------------------------
#define XS_SER_1(m1) this->serialize(obj.m1);
#define XS_SER_2(m1, m2)     \
    this->serialize(obj.m1); \
    this->serialize(obj.m2);
#define XS_SER_3(m1, m2, m3) \
    this->serialize(obj.m1); \
    this->serialize(obj.m2); \
    this->serialize(obj.m3);
#define XS_SER_4(m1, m2, m3, m4) \
    this->serialize(obj.m1);     \
    this->serialize(obj.m2);     \
    this->serialize(obj.m3);     \
    this->serialize(obj.m4);
#define XS_SER_5(m1, m2, m3, m4, m5) \
    this->serialize(obj.m1);         \
    this->serialize(obj.m2);         \
    this->serialize(obj.m3);         \
    this->serialize(obj.m4);         \
    this->serialize(obj.m5);
#define XS_SER_6(m1, m2, m3, m4, m5, m6) \
    this->serialize(obj.m1);             \
    this->serialize(obj.m2);             \
    this->serialize(obj.m3);             \
    this->serialize(obj.m4);             \
    this->serialize(obj.m5);             \
    this->serialize(obj.m6);
#define XS_SER_7(m1, m2, m3, m4, m5, m6, m7) \
    this->serialize(obj.m1);                 \
    this->serialize(obj.m2);                 \
    this->serialize(obj.m3);                 \
    this->serialize(obj.m4);                 \
    this->serialize(obj.m5);                 \
    this->serialize(obj.m6);                 \
    this->serialize(obj.m7);
#define XS_SER_8(m1, m2, m3, m4, m5, m6, m7, m8) \
    this->serialize(obj.m1);                     \
    this->serialize(obj.m2);                     \
    this->serialize(obj.m3);                     \
    this->serialize(obj.m4);                     \
    this->serialize(obj.m5);                     \
    this->serialize(obj.m6);                     \
    this->serialize(obj.m7);                     \
    this->serialize(obj.m8);
#define XS_SER_9(m1, m2, m3, m4, m5, m6, m7, m8, m9) \
    this->serialize(obj.m1);                         \
    this->serialize(obj.m2);                         \
    this->serialize(obj.m3);                         \
    this->serialize(obj.m4);                         \
    this->serialize(obj.m5);                         \
    this->serialize(obj.m6);                         \
    this->serialize(obj.m7);                         \
    this->serialize(obj.m8);                         \
    this->serialize(obj.m9);
#define XS_SER_10(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10) \
    this->serialize(obj.m1);                               \
    this->serialize(obj.m2);                               \
    this->serialize(obj.m3);                               \
    this->serialize(obj.m4);                               \
    this->serialize(obj.m5);                               \
    this->serialize(obj.m6);                               \
    this->serialize(obj.m7);                               \
    this->serialize(obj.m8);                               \
    this->serialize(obj.m9);                               \
    this->serialize(obj.m10);
#define XS_SER_11(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11) \
    this->serialize(obj.m1);                                    \
    this->serialize(obj.m2);                                    \
    this->serialize(obj.m3);                                    \
    this->serialize(obj.m4);                                    \
    this->serialize(obj.m5);                                    \
    this->serialize(obj.m6);                                    \
    this->serialize(obj.m7);                                    \
    this->serialize(obj.m8);                                    \
    this->serialize(obj.m9);                                    \
    this->serialize(obj.m10);                                   \
    this->serialize(obj.m11);
#define XS_SER_12(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12) \
    this->serialize(obj.m1);                                         \
    this->serialize(obj.m2);                                         \
    this->serialize(obj.m3);                                         \
    this->serialize(obj.m4);                                         \
    this->serialize(obj.m5);                                         \
    this->serialize(obj.m6);                                         \
    this->serialize(obj.m7);                                         \
    this->serialize(obj.m8);                                         \
    this->serialize(obj.m9);                                         \
    this->serialize(obj.m10);                                        \
    this->serialize(obj.m11);                                        \
    this->serialize(obj.m12);
#define XS_SER_13(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13) \
    this->serialize(obj.m1);                                              \
    this->serialize(obj.m2);                                              \
    this->serialize(obj.m3);                                              \
    this->serialize(obj.m4);                                              \
    this->serialize(obj.m5);                                              \
    this->serialize(obj.m6);                                              \
    this->serialize(obj.m7);                                              \
    this->serialize(obj.m8);                                              \
    this->serialize(obj.m9);                                              \
    this->serialize(obj.m10);                                             \
    this->serialize(obj.m11);                                             \
    this->serialize(obj.m12);                                             \
    this->serialize(obj.m13);
#define XS_SER_14(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14) \
    this->serialize(obj.m1);                                                   \
    this->serialize(obj.m2);                                                   \
    this->serialize(obj.m3);                                                   \
    this->serialize(obj.m4);                                                   \
    this->serialize(obj.m5);                                                   \
    this->serialize(obj.m6);                                                   \
    this->serialize(obj.m7);                                                   \
    this->serialize(obj.m8);                                                   \
    this->serialize(obj.m9);                                                   \
    this->serialize(obj.m10);                                                  \
    this->serialize(obj.m11);                                                  \
    this->serialize(obj.m12);                                                  \
    this->serialize(obj.m13);                                                  \
    this->serialize(obj.m14);
#define XS_SER_15(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15) \
    this->serialize(obj.m1);                                                        \
    this->serialize(obj.m2);                                                        \
    this->serialize(obj.m3);                                                        \
    this->serialize(obj.m4);                                                        \
    this->serialize(obj.m5);                                                        \
    this->serialize(obj.m6);                                                        \
    this->serialize(obj.m7);                                                        \
    this->serialize(obj.m8);                                                        \
    this->serialize(obj.m9);                                                        \
    this->serialize(obj.m10);                                                       \
    this->serialize(obj.m11);                                                       \
    this->serialize(obj.m12);                                                       \
    this->serialize(obj.m13);                                                       \
    this->serialize(obj.m14);                                                       \
    this->serialize(obj.m15);
#define XS_SER_16(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16) \
    this->serialize(obj.m1);                                                             \
    this->serialize(obj.m2);                                                             \
    this->serialize(obj.m3);                                                             \
    this->serialize(obj.m4);                                                             \
    this->serialize(obj.m5);                                                             \
    this->serialize(obj.m6);                                                             \
    this->serialize(obj.m7);                                                             \
    this->serialize(obj.m8);                                                             \
    this->serialize(obj.m9);                                                             \
    this->serialize(obj.m10);                                                            \
    this->serialize(obj.m11);                                                            \
    this->serialize(obj.m12);                                                            \
    this->serialize(obj.m13);                                                            \
    this->serialize(obj.m14);                                                            \
    this->serialize(obj.m15);                                                            \
    this->serialize(obj.m16);
#define XS_SER_17(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17) \
    this->serialize(obj.m1);                                                                  \
    this->serialize(obj.m2);                                                                  \
    this->serialize(obj.m3);                                                                  \
    this->serialize(obj.m4);                                                                  \
    this->serialize(obj.m5);                                                                  \
    this->serialize(obj.m6);                                                                  \
    this->serialize(obj.m7);                                                                  \
    this->serialize(obj.m8);                                                                  \
    this->serialize(obj.m9);                                                                  \
    this->serialize(obj.m10);                                                                 \
    this->serialize(obj.m11);                                                                 \
    this->serialize(obj.m12);                                                                 \
    this->serialize(obj.m13);                                                                 \
    this->serialize(obj.m14);                                                                 \
    this->serialize(obj.m15);                                                                 \
    this->serialize(obj.m16);                                                                 \
    this->serialize(obj.m17);
#define XS_SER_18(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18) \
    this->serialize(obj.m1);                                                                       \
    this->serialize(obj.m2);                                                                       \
    this->serialize(obj.m3);                                                                       \
    this->serialize(obj.m4);                                                                       \
    this->serialize(obj.m5);                                                                       \
    this->serialize(obj.m6);                                                                       \
    this->serialize(obj.m7);                                                                       \
    this->serialize(obj.m8);                                                                       \
    this->serialize(obj.m9);                                                                       \
    this->serialize(obj.m10);                                                                      \
    this->serialize(obj.m11);                                                                      \
    this->serialize(obj.m12);                                                                      \
    this->serialize(obj.m13);                                                                      \
    this->serialize(obj.m14);                                                                      \
    this->serialize(obj.m15);                                                                      \
    this->serialize(obj.m16);                                                                      \
    this->serialize(obj.m17);                                                                      \
    this->serialize(obj.m18);
#define XS_SER_19(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, \
                  m19)                                                                             \
    this->serialize(obj.m1);                                                                       \
    this->serialize(obj.m2);                                                                       \
    this->serialize(obj.m3);                                                                       \
    this->serialize(obj.m4);                                                                       \
    this->serialize(obj.m5);                                                                       \
    this->serialize(obj.m6);                                                                       \
    this->serialize(obj.m7);                                                                       \
    this->serialize(obj.m8);                                                                       \
    this->serialize(obj.m9);                                                                       \
    this->serialize(obj.m10);                                                                      \
    this->serialize(obj.m11);                                                                      \
    this->serialize(obj.m12);                                                                      \
    this->serialize(obj.m13);                                                                      \
    this->serialize(obj.m14);                                                                      \
    this->serialize(obj.m15);                                                                      \
    this->serialize(obj.m16);                                                                      \
    this->serialize(obj.m17);                                                                      \
    this->serialize(obj.m18);                                                                      \
    this->serialize(obj.m19);
#define XS_SER_20(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, \
                  m19, m20)                                                                        \
    this->serialize(obj.m1);                                                                       \
    this->serialize(obj.m2);                                                                       \
    this->serialize(obj.m3);                                                                       \
    this->serialize(obj.m4);                                                                       \
    this->serialize(obj.m5);                                                                       \
    this->serialize(obj.m6);                                                                       \
    this->serialize(obj.m7);                                                                       \
    this->serialize(obj.m8);                                                                       \
    this->serialize(obj.m9);                                                                       \
    this->serialize(obj.m10);                                                                      \
    this->serialize(obj.m11);                                                                      \
    this->serialize(obj.m12);                                                                      \
    this->serialize(obj.m13);                                                                      \
    this->serialize(obj.m14);                                                                      \
    this->serialize(obj.m15);                                                                      \
    this->serialize(obj.m16);                                                                      \
    this->serialize(obj.m17);                                                                      \
    this->serialize(obj.m18);                                                                      \
    this->serialize(obj.m19);                                                                      \
    this->serialize(obj.m20);
#define XS_SER_21(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, \
                  m19, m20, m21)                                                                   \
    this->serialize(obj.m1);                                                                       \
    this->serialize(obj.m2);                                                                       \
    this->serialize(obj.m3);                                                                       \
    this->serialize(obj.m4);                                                                       \
    this->serialize(obj.m5);                                                                       \
    this->serialize(obj.m6);                                                                       \
    this->serialize(obj.m7);                                                                       \
    this->serialize(obj.m8);                                                                       \
    this->serialize(obj.m9);                                                                       \
    this->serialize(obj.m10);                                                                      \
    this->serialize(obj.m11);                                                                      \
    this->serialize(obj.m12);                                                                      \
    this->serialize(obj.m13);                                                                      \
    this->serialize(obj.m14);                                                                      \
    this->serialize(obj.m15);                                                                      \
    this->serialize(obj.m16);                                                                      \
    this->serialize(obj.m17);                                                                      \
    this->serialize(obj.m18);                                                                      \
    this->serialize(obj.m19);                                                                      \
    this->serialize(obj.m20);                                                                      \
    this->serialize(obj.m21);
#define XS_SER_22(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, \
                  m19, m20, m21, m22)                                                              \
    this->serialize(obj.m1);                                                                       \
    this->serialize(obj.m2);                                                                       \
    this->serialize(obj.m3);                                                                       \
    this->serialize(obj.m4);                                                                       \
    this->serialize(obj.m5);                                                                       \
    this->serialize(obj.m6);                                                                       \
    this->serialize(obj.m7);                                                                       \
    this->serialize(obj.m8);                                                                       \
    this->serialize(obj.m9);                                                                       \
    this->serialize(obj.m10);                                                                      \
    this->serialize(obj.m11);                                                                      \
    this->serialize(obj.m12);                                                                      \
    this->serialize(obj.m13);                                                                      \
    this->serialize(obj.m14);                                                                      \
    this->serialize(obj.m15);                                                                      \
    this->serialize(obj.m16);                                                                      \
    this->serialize(obj.m17);                                                                      \
    this->serialize(obj.m18);                                                                      \
    this->serialize(obj.m19);                                                                      \
    this->serialize(obj.m20);                                                                      \
    this->serialize(obj.m21);                                                                      \
    this->serialize(obj.m22);
#define XS_SER_23(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, \
                  m19, m20, m21, m22, m23)                                                         \
    this->serialize(obj.m1);                                                                       \
    this->serialize(obj.m2);                                                                       \
    this->serialize(obj.m3);                                                                       \
    this->serialize(obj.m4);                                                                       \
    this->serialize(obj.m5);                                                                       \
    this->serialize(obj.m6);                                                                       \
    this->serialize(obj.m7);                                                                       \
    this->serialize(obj.m8);                                                                       \
    this->serialize(obj.m9);                                                                       \
    this->serialize(obj.m10);                                                                      \
    this->serialize(obj.m11);                                                                      \
    this->serialize(obj.m12);                                                                      \
    this->serialize(obj.m13);                                                                      \
    this->serialize(obj.m14);                                                                      \
    this->serialize(obj.m15);                                                                      \
    this->serialize(obj.m16);                                                                      \
    this->serialize(obj.m17);                                                                      \
    this->serialize(obj.m18);                                                                      \
    this->serialize(obj.m19);                                                                      \
    this->serialize(obj.m20);                                                                      \
    this->serialize(obj.m21);                                                                      \
    this->serialize(obj.m22);                                                                      \
    this->serialize(obj.m23);
#define XS_SER_24(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, \
                  m19, m20, m21, m22, m23, m24)                                                    \
    this->serialize(obj.m1);                                                                       \
    this->serialize(obj.m2);                                                                       \
    this->serialize(obj.m3);                                                                       \
    this->serialize(obj.m4);                                                                       \
    this->serialize(obj.m5);                                                                       \
    this->serialize(obj.m6);                                                                       \
    this->serialize(obj.m7);                                                                       \
    this->serialize(obj.m8);                                                                       \
    this->serialize(obj.m9);                                                                       \
    this->serialize(obj.m10);                                                                      \
    this->serialize(obj.m11);                                                                      \
    this->serialize(obj.m12);                                                                      \
    this->serialize(obj.m13);                                                                      \
    this->serialize(obj.m14);                                                                      \
    this->serialize(obj.m15);                                                                      \
    this->serialize(obj.m16);                                                                      \
    this->serialize(obj.m17);                                                                      \
    this->serialize(obj.m18);                                                                      \
    this->serialize(obj.m19);                                                                      \
    this->serialize(obj.m20);                                                                      \
    this->serialize(obj.m21);                                                                      \
    this->serialize(obj.m22);                                                                      \
    this->serialize(obj.m23);                                                                      \
    this->serialize(obj.m24);
#define XS_SER_25(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, \
                  m19, m20, m21, m22, m23, m24, m25)                                               \
    this->serialize(obj.m1);                                                                       \
    this->serialize(obj.m2);                                                                       \
    this->serialize(obj.m3);                                                                       \
    this->serialize(obj.m4);                                                                       \
    this->serialize(obj.m5);                                                                       \
    this->serialize(obj.m6);                                                                       \
    this->serialize(obj.m7);                                                                       \
    this->serialize(obj.m8);                                                                       \
    this->serialize(obj.m9);                                                                       \
    this->serialize(obj.m10);                                                                      \
    this->serialize(obj.m11);                                                                      \
    this->serialize(obj.m12);                                                                      \
    this->serialize(obj.m13);                                                                      \
    this->serialize(obj.m14);                                                                      \
    this->serialize(obj.m15);                                                                      \
    this->serialize(obj.m16);                                                                      \
    this->serialize(obj.m17);                                                                      \
    this->serialize(obj.m18);                                                                      \
    this->serialize(obj.m19);                                                                      \
    this->serialize(obj.m20);                                                                      \
    this->serialize(obj.m21);                                                                      \
    this->serialize(obj.m22);                                                                      \
    this->serialize(obj.m23);                                                                      \
    this->serialize(obj.m24);                                                                      \
    this->serialize(obj.m25);
#define XS_SER_26(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, \
                  m19, m20, m21, m22, m23, m24, m25, m26)                                          \
    this->serialize(obj.m1);                                                                       \
    this->serialize(obj.m2);                                                                       \
    this->serialize(obj.m3);                                                                       \
    this->serialize(obj.m4);                                                                       \
    this->serialize(obj.m5);                                                                       \
    this->serialize(obj.m6);                                                                       \
    this->serialize(obj.m7);                                                                       \
    this->serialize(obj.m8);                                                                       \
    this->serialize(obj.m9);                                                                       \
    this->serialize(obj.m10);                                                                      \
    this->serialize(obj.m11);                                                                      \
    this->serialize(obj.m12);                                                                      \
    this->serialize(obj.m13);                                                                      \
    this->serialize(obj.m14);                                                                      \
    this->serialize(obj.m15);                                                                      \
    this->serialize(obj.m16);                                                                      \
    this->serialize(obj.m17);                                                                      \
    this->serialize(obj.m18);                                                                      \
    this->serialize(obj.m19);                                                                      \
    this->serialize(obj.m20);                                                                      \
    this->serialize(obj.m21);                                                                      \
    this->serialize(obj.m22);                                                                      \
    this->serialize(obj.m23);                                                                      \
    this->serialize(obj.m24);                                                                      \
    this->serialize(obj.m25);                                                                      \
    this->serialize(obj.m26);
#define XS_SER_27(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, \
                  m19, m20, m21, m22, m23, m24, m25, m26, m27)                                     \
    this->serialize(obj.m1);                                                                       \
    this->serialize(obj.m2);                                                                       \
    this->serialize(obj.m3);                                                                       \
    this->serialize(obj.m4);                                                                       \
    this->serialize(obj.m5);                                                                       \
    this->serialize(obj.m6);                                                                       \
    this->serialize(obj.m7);                                                                       \
    this->serialize(obj.m8);                                                                       \
    this->serialize(obj.m9);                                                                       \
    this->serialize(obj.m10);                                                                      \
    this->serialize(obj.m11);                                                                      \
    this->serialize(obj.m12);                                                                      \
    this->serialize(obj.m13);                                                                      \
    this->serialize(obj.m14);                                                                      \
    this->serialize(obj.m15);                                                                      \
    this->serialize(obj.m16);                                                                      \
    this->serialize(obj.m17);                                                                      \
    this->serialize(obj.m18);                                                                      \
    this->serialize(obj.m19);                                                                      \
    this->serialize(obj.m20);                                                                      \
    this->serialize(obj.m21);                                                                      \
    this->serialize(obj.m22);                                                                      \
    this->serialize(obj.m23);                                                                      \
    this->serialize(obj.m24);                                                                      \
    this->serialize(obj.m25);                                                                      \
    this->serialize(obj.m26);                                                                      \
    this->serialize(obj.m27);
#define XS_SER_28(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, \
                  m19, m20, m21, m22, m23, m24, m25, m26, m27, m28)                                \
    this->serialize(obj.m1);                                                                       \
    this->serialize(obj.m2);                                                                       \
    this->serialize(obj.m3);                                                                       \
    this->serialize(obj.m4);                                                                       \
    this->serialize(obj.m5);                                                                       \
    this->serialize(obj.m6);                                                                       \
    this->serialize(obj.m7);                                                                       \
    this->serialize(obj.m8);                                                                       \
    this->serialize(obj.m9);                                                                       \
    this->serialize(obj.m10);                                                                      \
    this->serialize(obj.m11);                                                                      \
    this->serialize(obj.m12);                                                                      \
    this->serialize(obj.m13);                                                                      \
    this->serialize(obj.m14);                                                                      \
    this->serialize(obj.m15);                                                                      \
    this->serialize(obj.m16);                                                                      \
    this->serialize(obj.m17);                                                                      \
    this->serialize(obj.m18);                                                                      \
    this->serialize(obj.m19);                                                                      \
    this->serialize(obj.m20);                                                                      \
    this->serialize(obj.m21);                                                                      \
    this->serialize(obj.m22);                                                                      \
    this->serialize(obj.m23);                                                                      \
    this->serialize(obj.m24);                                                                      \
    this->serialize(obj.m25);                                                                      \
    this->serialize(obj.m26);                                                                      \
    this->serialize(obj.m27);                                                                      \
    this->serialize(obj.m28);
#define XS_SER_29(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, \
                  m19, m20, m21, m22, m23, m24, m25, m26, m27, m28, m29)                           \
    this->serialize(obj.m1);                                                                       \
    this->serialize(obj.m2);                                                                       \
    this->serialize(obj.m3);                                                                       \
    this->serialize(obj.m4);                                                                       \
    this->serialize(obj.m5);                                                                       \
    this->serialize(obj.m6);                                                                       \
    this->serialize(obj.m7);                                                                       \
    this->serialize(obj.m8);                                                                       \
    this->serialize(obj.m9);                                                                       \
    this->serialize(obj.m10);                                                                      \
    this->serialize(obj.m11);                                                                      \
    this->serialize(obj.m12);                                                                      \
    this->serialize(obj.m13);                                                                      \
    this->serialize(obj.m14);                                                                      \
    this->serialize(obj.m15);                                                                      \
    this->serialize(obj.m16);                                                                      \
    this->serialize(obj.m17);                                                                      \
    this->serialize(obj.m18);                                                                      \
    this->serialize(obj.m19);                                                                      \
    this->serialize(obj.m20);                                                                      \
    this->serialize(obj.m21);                                                                      \
    this->serialize(obj.m22);                                                                      \
    this->serialize(obj.m23);                                                                      \
    this->serialize(obj.m24);                                                                      \
    this->serialize(obj.m25);                                                                      \
    this->serialize(obj.m26);                                                                      \
    this->serialize(obj.m27);                                                                      \
    this->serialize(obj.m28);                                                                      \
    this->serialize(obj.m29);
#define XS_SER_30(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, \
                  m19, m20, m21, m22, m23, m24, m25, m26, m27, m28, m29, m30)                      \
    this->serialize(obj.m1);                                                                       \
    this->serialize(obj.m2);                                                                       \
    this->serialize(obj.m3);                                                                       \
    this->serialize(obj.m4);                                                                       \
    this->serialize(obj.m5);                                                                       \
    this->serialize(obj.m6);                                                                       \
    this->serialize(obj.m7);                                                                       \
    this->serialize(obj.m8);                                                                       \
    this->serialize(obj.m9);                                                                       \
    this->serialize(obj.m10);                                                                      \
    this->serialize(obj.m11);                                                                      \
    this->serialize(obj.m12);                                                                      \
    this->serialize(obj.m13);                                                                      \
    this->serialize(obj.m14);                                                                      \
    this->serialize(obj.m15);                                                                      \
    this->serialize(obj.m16);                                                                      \
    this->serialize(obj.m17);                                                                      \
    this->serialize(obj.m18);                                                                      \
    this->serialize(obj.m19);                                                                      \
    this->serialize(obj.m20);                                                                      \
    this->serialize(obj.m21);                                                                      \
    this->serialize(obj.m22);                                                                      \
    this->serialize(obj.m23);                                                                      \
    this->serialize(obj.m24);                                                                      \
    this->serialize(obj.m25);                                                                      \
    this->serialize(obj.m26);                                                                      \
    this->serialize(obj.m27);                                                                      \
    this->serialize(obj.m28);                                                                      \
    this->serialize(obj.m29);                                                                      \
    this->serialize(obj.m30);
#define XS_SER_31(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, \
                  m19, m20, m21, m22, m23, m24, m25, m26, m27, m28, m29, m30, m31)                 \
    this->serialize(obj.m1);                                                                       \
    this->serialize(obj.m2);                                                                       \
    this->serialize(obj.m3);                                                                       \
    this->serialize(obj.m4);                                                                       \
    this->serialize(obj.m5);                                                                       \
    this->serialize(obj.m6);                                                                       \
    this->serialize(obj.m7);                                                                       \
    this->serialize(obj.m8);                                                                       \
    this->serialize(obj.m9);                                                                       \
    this->serialize(obj.m10);                                                                      \
    this->serialize(obj.m11);                                                                      \
    this->serialize(obj.m12);                                                                      \
    this->serialize(obj.m13);                                                                      \
    this->serialize(obj.m14);                                                                      \
    this->serialize(obj.m15);                                                                      \
    this->serialize(obj.m16);                                                                      \
    this->serialize(obj.m17);                                                                      \
    this->serialize(obj.m18);                                                                      \
    this->serialize(obj.m19);                                                                      \
    this->serialize(obj.m20);                                                                      \
    this->serialize(obj.m21);                                                                      \
    this->serialize(obj.m22);                                                                      \
    this->serialize(obj.m23);                                                                      \
    this->serialize(obj.m24);                                                                      \
    this->serialize(obj.m25);                                                                      \
    this->serialize(obj.m26);                                                                      \
    this->serialize(obj.m27);                                                                      \
    this->serialize(obj.m28);                                                                      \
    this->serialize(obj.m29);                                                                      \
    this->serialize(obj.m30);                                                                      \
    this->serialize(obj.m31);
#define XS_SER_32(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, m18, \
                  m19, m20, m21, m22, m23, m24, m25, m26, m27, m28, m29, m30, m31, m32)            \
    this->serialize(obj.m1);                                                                       \
    this->serialize(obj.m2);                                                                       \
    this->serialize(obj.m3);                                                                       \
    this->serialize(obj.m4);                                                                       \
    this->serialize(obj.m5);                                                                       \
    this->serialize(obj.m6);                                                                       \
    this->serialize(obj.m7);                                                                       \
    this->serialize(obj.m8);                                                                       \
    this->serialize(obj.m9);                                                                       \
    this->serialize(obj.m10);                                                                      \
    this->serialize(obj.m11);                                                                      \
    this->serialize(obj.m12);                                                                      \
    this->serialize(obj.m13);                                                                      \
    this->serialize(obj.m14);                                                                      \
    this->serialize(obj.m15);                                                                      \
    this->serialize(obj.m16);                                                                      \
    this->serialize(obj.m17);                                                                      \
    this->serialize(obj.m18);                                                                      \
    this->serialize(obj.m19);                                                                      \
    this->serialize(obj.m20);                                                                      \
    this->serialize(obj.m21);                                                                      \
    this->serialize(obj.m22);                                                                      \
    this->serialize(obj.m23);                                                                      \
    this->serialize(obj.m24);                                                                      \
    this->serialize(obj.m25);                                                                      \
    this->serialize(obj.m26);                                                                      \
    this->serialize(obj.m27);                                                                      \
    this->serialize(obj.m28);                                                                      \
    this->serialize(obj.m29);                                                                      \
    this->serialize(obj.m30);                                                                      \
    this->serialize(obj.m31);                                                                      \
    this->serialize(obj.m32);

#define XS_DESER_1(m1)              \
    if (!this->deserialize(obj.m1)) \
        return false;
#define XS_DESER_2(m1, m2)          \
    if (!this->deserialize(obj.m1)) \
        return false;               \
    if (!this->deserialize(obj.m2)) \
        return false;
#define XS_DESER_3(m1, m2, m3)      \
    if (!this->deserialize(obj.m1)) \
        return false;               \
    if (!this->deserialize(obj.m2)) \
        return false;               \
    if (!this->deserialize(obj.m3)) \
        return false;
#define XS_DESER_4(m1, m2, m3, m4)  \
    if (!this->deserialize(obj.m1)) \
        return false;               \
    if (!this->deserialize(obj.m2)) \
        return false;               \
    if (!this->deserialize(obj.m3)) \
        return false;               \
    if (!this->deserialize(obj.m4)) \
        return false;
#define XS_DESER_5(m1, m2, m3, m4, m5) \
    if (!this->deserialize(obj.m1))    \
        return false;                  \
    if (!this->deserialize(obj.m2))    \
        return false;                  \
    if (!this->deserialize(obj.m3))    \
        return false;                  \
    if (!this->deserialize(obj.m4))    \
        return false;                  \
    if (!this->deserialize(obj.m5))    \
        return false;
#define XS_DESER_6(m1, m2, m3, m4, m5, m6) \
    if (!this->deserialize(obj.m1))        \
        return false;                      \
    if (!this->deserialize(obj.m2))        \
        return false;                      \
    if (!this->deserialize(obj.m3))        \
        return false;                      \
    if (!this->deserialize(obj.m4))        \
        return false;                      \
    if (!this->deserialize(obj.m5))        \
        return false;                      \
    if (!this->deserialize(obj.m6))        \
        return false;
#define XS_DESER_7(m1, m2, m3, m4, m5, m6, m7) \
    if (!this->deserialize(obj.m1))            \
        return false;                          \
    if (!this->deserialize(obj.m2))            \
        return false;                          \
    if (!this->deserialize(obj.m3))            \
        return false;                          \
    if (!this->deserialize(obj.m4))            \
        return false;                          \
    if (!this->deserialize(obj.m5))            \
        return false;                          \
    if (!this->deserialize(obj.m6))            \
        return false;                          \
    if (!this->deserialize(obj.m7))            \
        return false;
#define XS_DESER_8(m1, m2, m3, m4, m5, m6, m7, m8) \
    if (!this->deserialize(obj.m1))                \
        return false;                              \
    if (!this->deserialize(obj.m2))                \
        return false;                              \
    if (!this->deserialize(obj.m3))                \
        return false;                              \
    if (!this->deserialize(obj.m4))                \
        return false;                              \
    if (!this->deserialize(obj.m5))                \
        return false;                              \
    if (!this->deserialize(obj.m6))                \
        return false;                              \
    if (!this->deserialize(obj.m7))                \
        return false;                              \
    if (!this->deserialize(obj.m8))                \
        return false;
#define XS_DESER_9(m1, m2, m3, m4, m5, m6, m7, m8, m9) \
    if (!this->deserialize(obj.m1))                    \
        return false;                                  \
    if (!this->deserialize(obj.m2))                    \
        return false;                                  \
    if (!this->deserialize(obj.m3))                    \
        return false;                                  \
    if (!this->deserialize(obj.m4))                    \
        return false;                                  \
    if (!this->deserialize(obj.m5))                    \
        return false;                                  \
    if (!this->deserialize(obj.m6))                    \
        return false;                                  \
    if (!this->deserialize(obj.m7))                    \
        return false;                                  \
    if (!this->deserialize(obj.m8))                    \
        return false;                                  \
    if (!this->deserialize(obj.m9))                    \
        return false;
#define XS_DESER_10(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10) \
    if (!this->deserialize(obj.m1))                          \
        return false;                                        \
    if (!this->deserialize(obj.m2))                          \
        return false;                                        \
    if (!this->deserialize(obj.m3))                          \
        return false;                                        \
    if (!this->deserialize(obj.m4))                          \
        return false;                                        \
    if (!this->deserialize(obj.m5))                          \
        return false;                                        \
    if (!this->deserialize(obj.m6))                          \
        return false;                                        \
    if (!this->deserialize(obj.m7))                          \
        return false;                                        \
    if (!this->deserialize(obj.m8))                          \
        return false;                                        \
    if (!this->deserialize(obj.m9))                          \
        return false;                                        \
    if (!this->deserialize(obj.m10))                         \
        return false;
#define XS_DESER_11(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11) \
    if (!this->deserialize(obj.m1))                               \
        return false;                                             \
    if (!this->deserialize(obj.m2))                               \
        return false;                                             \
    if (!this->deserialize(obj.m3))                               \
        return false;                                             \
    if (!this->deserialize(obj.m4))                               \
        return false;                                             \
    if (!this->deserialize(obj.m5))                               \
        return false;                                             \
    if (!this->deserialize(obj.m6))                               \
        return false;                                             \
    if (!this->deserialize(obj.m7))                               \
        return false;                                             \
    if (!this->deserialize(obj.m8))                               \
        return false;                                             \
    if (!this->deserialize(obj.m9))                               \
        return false;                                             \
    if (!this->deserialize(obj.m10))                              \
        return false;                                             \
    if (!this->deserialize(obj.m11))                              \
        return false;
#define XS_DESER_12(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12) \
    if (!this->deserialize(obj.m1))                                    \
        return false;                                                  \
    if (!this->deserialize(obj.m2))                                    \
        return false;                                                  \
    if (!this->deserialize(obj.m3))                                    \
        return false;                                                  \
    if (!this->deserialize(obj.m4))                                    \
        return false;                                                  \
    if (!this->deserialize(obj.m5))                                    \
        return false;                                                  \
    if (!this->deserialize(obj.m6))                                    \
        return false;                                                  \
    if (!this->deserialize(obj.m7))                                    \
        return false;                                                  \
    if (!this->deserialize(obj.m8))                                    \
        return false;                                                  \
    if (!this->deserialize(obj.m9))                                    \
        return false;                                                  \
    if (!this->deserialize(obj.m10))                                   \
        return false;                                                  \
    if (!this->deserialize(obj.m11))                                   \
        return false;                                                  \
    if (!this->deserialize(obj.m12))                                   \
        return false;
#define XS_DESER_13(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13) \
    if (!this->deserialize(obj.m1))                                         \
        return false;                                                       \
    if (!this->deserialize(obj.m2))                                         \
        return false;                                                       \
    if (!this->deserialize(obj.m3))                                         \
        return false;                                                       \
    if (!this->deserialize(obj.m4))                                         \
        return false;                                                       \
    if (!this->deserialize(obj.m5))                                         \
        return false;                                                       \
    if (!this->deserialize(obj.m6))                                         \
        return false;                                                       \
    if (!this->deserialize(obj.m7))                                         \
        return false;                                                       \
    if (!this->deserialize(obj.m8))                                         \
        return false;                                                       \
    if (!this->deserialize(obj.m9))                                         \
        return false;                                                       \
    if (!this->deserialize(obj.m10))                                        \
        return false;                                                       \
    if (!this->deserialize(obj.m11))                                        \
        return false;                                                       \
    if (!this->deserialize(obj.m12))                                        \
        return false;                                                       \
    if (!this->deserialize(obj.m13))                                        \
        return false;
#define XS_DESER_14(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14) \
    if (!this->deserialize(obj.m1))                                              \
        return false;                                                            \
    if (!this->deserialize(obj.m2))                                              \
        return false;                                                            \
    if (!this->deserialize(obj.m3))                                              \
        return false;                                                            \
    if (!this->deserialize(obj.m4))                                              \
        return false;                                                            \
    if (!this->deserialize(obj.m5))                                              \
        return false;                                                            \
    if (!this->deserialize(obj.m6))                                              \
        return false;                                                            \
    if (!this->deserialize(obj.m7))                                              \
        return false;                                                            \
    if (!this->deserialize(obj.m8))                                              \
        return false;                                                            \
    if (!this->deserialize(obj.m9))                                              \
        return false;                                                            \
    if (!this->deserialize(obj.m10))                                             \
        return false;                                                            \
    if (!this->deserialize(obj.m11))                                             \
        return false;                                                            \
    if (!this->deserialize(obj.m12))                                             \
        return false;                                                            \
    if (!this->deserialize(obj.m13))                                             \
        return false;                                                            \
    if (!this->deserialize(obj.m14))                                             \
        return false;
#define XS_DESER_15(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15) \
    if (!this->deserialize(obj.m1))                                                   \
        return false;                                                                 \
    if (!this->deserialize(obj.m2))                                                   \
        return false;                                                                 \
    if (!this->deserialize(obj.m3))                                                   \
        return false;                                                                 \
    if (!this->deserialize(obj.m4))                                                   \
        return false;                                                                 \
    if (!this->deserialize(obj.m5))                                                   \
        return false;                                                                 \
    if (!this->deserialize(obj.m6))                                                   \
        return false;                                                                 \
    if (!this->deserialize(obj.m7))                                                   \
        return false;                                                                 \
    if (!this->deserialize(obj.m8))                                                   \
        return false;                                                                 \
    if (!this->deserialize(obj.m9))                                                   \
        return false;                                                                 \
    if (!this->deserialize(obj.m10))                                                  \
        return false;                                                                 \
    if (!this->deserialize(obj.m11))                                                  \
        return false;                                                                 \
    if (!this->deserialize(obj.m12))                                                  \
        return false;                                                                 \
    if (!this->deserialize(obj.m13))                                                  \
        return false;                                                                 \
    if (!this->deserialize(obj.m14))                                                  \
        return false;                                                                 \
    if (!this->deserialize(obj.m15))                                                  \
        return false;
#define XS_DESER_16(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16) \
    if (!this->deserialize(obj.m1))                                                        \
        return false;                                                                      \
    if (!this->deserialize(obj.m2))                                                        \
        return false;                                                                      \
    if (!this->deserialize(obj.m3))                                                        \
        return false;                                                                      \
    if (!this->deserialize(obj.m4))                                                        \
        return false;                                                                      \
    if (!this->deserialize(obj.m5))                                                        \
        return false;                                                                      \
    if (!this->deserialize(obj.m6))                                                        \
        return false;                                                                      \
    if (!this->deserialize(obj.m7))                                                        \
        return false;                                                                      \
    if (!this->deserialize(obj.m8))                                                        \
        return false;                                                                      \
    if (!this->deserialize(obj.m9))                                                        \
        return false;                                                                      \
    if (!this->deserialize(obj.m10))                                                       \
        return false;                                                                      \
    if (!this->deserialize(obj.m11))                                                       \
        return false;                                                                      \
    if (!this->deserialize(obj.m12))                                                       \
        return false;                                                                      \
    if (!this->deserialize(obj.m13))                                                       \
        return false;                                                                      \
    if (!this->deserialize(obj.m14))                                                       \
        return false;                                                                      \
    if (!this->deserialize(obj.m15))                                                       \
        return false;                                                                      \
    if (!this->deserialize(obj.m16))                                                       \
        return false;
#define XS_DESER_17(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17) \
    if (!this->deserialize(obj.m1))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m2))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m3))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m4))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m5))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m6))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m7))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m8))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m9))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m10))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m11))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m12))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m13))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m14))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m15))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m16))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m17))                                                            \
        return false;
#define XS_DESER_18(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, \
                    m18)                                                                        \
    if (!this->deserialize(obj.m1))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m2))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m3))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m4))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m5))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m6))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m7))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m8))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m9))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m10))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m11))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m12))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m13))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m14))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m15))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m16))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m17))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m18))                                                            \
        return false;
#define XS_DESER_19(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, \
                    m18, m19)                                                                   \
    if (!this->deserialize(obj.m1))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m2))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m3))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m4))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m5))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m6))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m7))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m8))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m9))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m10))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m11))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m12))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m13))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m14))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m15))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m16))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m17))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m18))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m19))                                                            \
        return false;
#define XS_DESER_20(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, \
                    m18, m19, m20)                                                              \
    if (!this->deserialize(obj.m1))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m2))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m3))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m4))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m5))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m6))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m7))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m8))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m9))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m10))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m11))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m12))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m13))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m14))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m15))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m16))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m17))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m18))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m19))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m20))                                                            \
        return false;
#define XS_DESER_21(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, \
                    m18, m19, m20, m21)                                                         \
    if (!this->deserialize(obj.m1))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m2))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m3))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m4))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m5))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m6))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m7))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m8))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m9))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m10))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m11))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m12))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m13))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m14))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m15))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m16))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m17))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m18))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m19))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m20))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m21))                                                            \
        return false;
#define XS_DESER_22(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, \
                    m18, m19, m20, m21, m22)                                                    \
    if (!this->deserialize(obj.m1))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m2))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m3))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m4))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m5))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m6))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m7))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m8))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m9))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m10))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m11))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m12))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m13))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m14))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m15))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m16))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m17))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m18))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m19))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m20))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m21))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m22))                                                            \
        return false;
#define XS_DESER_23(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, \
                    m18, m19, m20, m21, m22, m23)                                               \
    if (!this->deserialize(obj.m1))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m2))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m3))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m4))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m5))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m6))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m7))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m8))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m9))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m10))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m11))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m12))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m13))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m14))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m15))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m16))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m17))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m18))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m19))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m20))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m21))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m22))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m23))                                                            \
        return false;
#define XS_DESER_24(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, \
                    m18, m19, m20, m21, m22, m23, m24)                                          \
    if (!this->deserialize(obj.m1))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m2))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m3))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m4))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m5))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m6))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m7))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m8))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m9))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m10))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m11))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m12))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m13))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m14))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m15))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m16))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m17))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m18))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m19))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m20))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m21))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m22))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m23))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m24))                                                            \
        return false;
#define XS_DESER_25(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, \
                    m18, m19, m20, m21, m22, m23, m24, m25)                                     \
    if (!this->deserialize(obj.m1))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m2))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m3))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m4))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m5))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m6))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m7))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m8))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m9))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m10))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m11))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m12))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m13))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m14))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m15))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m16))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m17))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m18))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m19))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m20))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m21))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m22))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m23))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m24))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m25))                                                            \
        return false;
#define XS_DESER_26(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, \
                    m18, m19, m20, m21, m22, m23, m24, m25, m26)                                \
    if (!this->deserialize(obj.m1))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m2))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m3))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m4))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m5))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m6))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m7))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m8))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m9))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m10))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m11))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m12))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m13))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m14))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m15))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m16))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m17))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m18))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m19))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m20))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m21))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m22))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m23))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m24))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m25))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m26))                                                            \
        return false;
#define XS_DESER_27(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, \
                    m18, m19, m20, m21, m22, m23, m24, m25, m26, m27)                           \
    if (!this->deserialize(obj.m1))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m2))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m3))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m4))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m5))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m6))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m7))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m8))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m9))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m10))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m11))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m12))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m13))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m14))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m15))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m16))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m17))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m18))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m19))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m20))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m21))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m22))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m23))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m24))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m25))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m26))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m27))                                                            \
        return false;
#define XS_DESER_28(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, \
                    m18, m19, m20, m21, m22, m23, m24, m25, m26, m27, m28)                      \
    if (!this->deserialize(obj.m1))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m2))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m3))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m4))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m5))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m6))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m7))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m8))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m9))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m10))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m11))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m12))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m13))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m14))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m15))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m16))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m17))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m18))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m19))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m20))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m21))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m22))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m23))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m24))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m25))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m26))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m27))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m28))                                                            \
        return false;
#define XS_DESER_29(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, \
                    m18, m19, m20, m21, m22, m23, m24, m25, m26, m27, m28, m29)                 \
    if (!this->deserialize(obj.m1))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m2))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m3))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m4))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m5))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m6))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m7))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m8))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m9))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m10))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m11))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m12))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m13))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m14))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m15))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m16))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m17))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m18))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m19))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m20))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m21))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m22))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m23))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m24))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m25))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m26))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m27))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m28))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m29))                                                            \
        return false;
#define XS_DESER_30(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, \
                    m18, m19, m20, m21, m22, m23, m24, m25, m26, m27, m28, m29, m30)            \
    if (!this->deserialize(obj.m1))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m2))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m3))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m4))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m5))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m6))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m7))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m8))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m9))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m10))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m11))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m12))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m13))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m14))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m15))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m16))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m17))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m18))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m19))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m20))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m21))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m22))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m23))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m24))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m25))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m26))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m27))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m28))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m29))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m30))                                                            \
        return false;
#define XS_DESER_31(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, \
                    m18, m19, m20, m21, m22, m23, m24, m25, m26, m27, m28, m29, m30, m31)       \
    if (!this->deserialize(obj.m1))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m2))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m3))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m4))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m5))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m6))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m7))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m8))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m9))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m10))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m11))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m12))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m13))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m14))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m15))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m16))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m17))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m18))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m19))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m20))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m21))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m22))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m23))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m24))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m25))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m26))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m27))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m28))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m29))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m30))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m31))                                                            \
        return false;
#define XS_DESER_32(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16, m17, \
                    m18, m19, m20, m21, m22, m23, m24, m25, m26, m27, m28, m29, m30, m31, m32)  \
    if (!this->deserialize(obj.m1))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m2))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m3))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m4))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m5))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m6))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m7))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m8))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m9))                                                             \
        return false;                                                                           \
    if (!this->deserialize(obj.m10))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m11))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m12))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m13))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m14))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m15))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m16))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m17))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m18))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m19))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m20))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m21))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m22))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m23))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m24))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m25))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m26))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m27))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m28))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m29))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m30))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m31))                                                            \
        return false;                                                                           \
    if (!this->deserialize(obj.m32))                                                            \
        return false;

//---------------------------------------------------------------------
// 兼容旧版 _SERIALIZE / _SERIALIZE2 / ... 宏 (委托给 XSER_OUT)
//---------------------------------------------------------------------
#define _SERIALIZE(Type, ...) XSER_OUT(Type, __VA_ARGS__)
#define _SERIALIZE2(Type, ...) XSER_OUT(Type, __VA_ARGS__)
#define _SERIALIZE3(Type, ...) XSER_OUT(Type, __VA_ARGS__)
#define _SERIALIZE4(Type, ...) XSER_OUT(Type, __VA_ARGS__)
#define _SERIALIZE5(Type, ...) XSER_OUT(Type, __VA_ARGS__)
#define _SERIALIZE6(Type, ...) XSER_OUT(Type, __VA_ARGS__)
#define _SERIALIZE7(Type, ...) XSER_OUT(Type, __VA_ARGS__)
#define _SERIALIZE8(Type, ...) XSER_OUT(Type, __VA_ARGS__)

#endif  // SERIALIZE_H
