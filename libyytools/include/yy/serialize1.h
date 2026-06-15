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
// 缂栬瘧鍣ㄧ増鏈笌 C++ 鏍囧噯鐗堟湰鑷姩妫€娴?
//=============================================================================
// 浼樺厛绾? 鎵嬪姩瀹?> 鑷姩妫€娴?
//   SERIALIZE_CPP03       - 寮哄埗浣跨敤 C++03 鍏煎妯″紡
//   SERIALIZE_CPP14       - 寮哄埗浣跨敤 C++14 妯″紡
//   SERIALIZE_CPP17       - 寮哄埗浣跨敤 C++17 妯″紡
//   SERIALIZE_CPP20       - 寮哄埗浣跨敤 C++20 妯″紡
//
// 鑷姩妫€娴嬬瓥鐣?
//   1. 妫€娴?MSVC 鐗堟湰: _MSC_VER < 1700 瑙嗕负 MSVC2010 (C++11 涓嶅畬鏁?
//   2. 妫€娴?__cplusplus 瀹忓垽鏂?C++ 鏍囧噯鐗堟湰
//   3. 妫€娴?__cpp_* 鐗规€у畯鍋氭洿绮剧粏鐨勫垽鏂?

#if !defined(SERIALIZE_CPP03) && !defined(SERIALIZE_CPP14) && \
    !defined(SERIALIZE_CPP17) && !defined(SERIALIZE_CPP20)

// -- 鑷姩妫€娴?MSVC2010 (C++11 涓嶅畬鏁? --
#    if defined(_MSC_VER) && _MSC_VER < 1700
#        define SERIALIZE_MSVC2010 1
#        define SERIALIZE_CPP03    1
#    endif

// -- 妫€娴?C++20 鐗规€?--
#    if !defined(SERIALIZE_CPP03) && !defined(SERIALIZE_CPP14) && \
        !defined(SERIALIZE_CPP17)
// __cpp_concepts 鏄?C++20 concepts 鐨勬寚绀哄畯
#        if (defined(__cpp_concepts) && __cpp_concepts >= 201907L) || \
            (defined(_MSVC_LANG) && _MSVC_LANG >= 202002L) ||        \
            (defined(__cplusplus) && __cplusplus >= 202002L)
#            define SERIALIZE_CPP20 1
#        endif
#    endif

// -- 妫€娴?C++17 鐗规€?--
#    if !defined(SERIALIZE_CPP03) && !defined(SERIALIZE_CPP14) &&    \
        !defined(SERIALIZE_CPP17) && !defined(SERIALIZE_CPP20)
#        if (defined(__cpp_if_constexpr) && __cpp_if_constexpr >= 201606L) || \
            (defined(_MSVC_LANG) && _MSVC_LANG >= 201703L) ||                 \
            (defined(__cplusplus) && __cplusplus >= 201703L)
#            define SERIALIZE_CPP17 1
#        endif
#    endif

// -- 妫€娴?C++14 鐗规€?--
#    if !defined(SERIALIZE_CPP03) && !defined(SERIALIZE_CPP14) &&    \
        !defined(SERIALIZE_CPP17) && !defined(SERIALIZE_CPP20)
#        if (defined(__cpp_generic_lambdas) && __cpp_generic_lambdas >= 201304L) || \
            (defined(_MSVC_LANG) && _MSVC_LANG >= 201402L) ||                      \
            (defined(__cplusplus) && __cplusplus >= 201402L)
#            define SERIALIZE_CPP14 1
#        endif
#    endif

// -- 鍏滃簳: 濡傛灉閮戒笉婊¤冻锛屽垯瑙嗕负 C++11 (宸插寘鍚熀纭€鏀寔) --
#    if !defined(SERIALIZE_CPP03) && !defined(SERIALIZE_CPP14) && \
        !defined(SERIALIZE_CPP17) && !defined(SERIALIZE_CPP20)
// C++11 鏄粯璁ゅ熀绾匡紝涓嶉渶瑕侀澶栧畯
#    endif

#endif  // !鎵嬪姩鎸囧畾鐗堟湰

//=============================================================================
// C++20 棰濆澶存枃浠?
//=============================================================================
#if defined(SERIALIZE_CPP20)
#    include <concepts>
#    include <span>
#    include <type_traits>
#endif

//=============================================================================
// C++17 棰濆澶存枃浠朵笌宸ュ叿
//=============================================================================
#if defined(SERIALIZE_CPP17) && !defined(SERIALIZE_CPP20)
#    include <type_traits>
#endif

//=============================================================================
// 鐗堟湰鐩稿叧鐨勫畯涓庣被鍨嬪埆鍚?
//=============================================================================

// -- C++20: 鍓嶇疆澹版槑 (concepts 闇€瑕佸紩鐢?serializer/deserializer) --
#if defined(SERIALIZE_CPP20)
namespace serialize {
class serializer;
class deserializer;
}  // namespace serialize

#endif  // SERIALIZE_CPP20

// -- C++17: if constexpr 杈呭姪 (涔熷彲鍦?C++20 涓娇鐢? --
#if defined(SERIALIZE_CPP17) || defined(SERIALIZE_CPP20)
#    define SERIALIZE_IF_CONSTEXPR if constexpr
#else
#    define SERIALIZE_IF_CONSTEXPR if
#endif

// 鍘嬬缉绠楁硶鎺ュ彛
template <typename T>
concept compressible = requires( T obj ) {
    { obj.compress() } -> std::same_as<std::string>;
};

template <typename T>
concept decompressible = requires( T obj ) {
    { obj.decompress( std::string{} ) } -> std::same_as<T>;
};

// -- C++20: concept dispatch 鍑芥暟澹版槑 (瀹炵幇鍦?serializer/deserializer 瀹氫箟涔嬪悗) --

// serialize 鍒嗗彂: 浼樺厛鍖归厤 user_serializable, 鍚﹀垯璧?trivially_serializable
template <typename T>
void serialize_dispatch( serializer& ser, const T& obj )
    requires user_serializable<T>;

template <typename T>
void serialize_dispatch( serializer& ser, const T& obj )
    requires( !user_serializable<T> && trivially_serializable<T> );

// deserialize 鍒嗗彂
template <typename T>
bool deserialize_dispatch( deserializer& deser, T& obj )
    requires user_serializable<T>;

template <typename T>
bool deserialize_dispatch( deserializer& deser, T& obj )
    requires( !user_serializable<T> && trivially_serializable<T> );

}  // namespace detail
}  // namespace serialize

#endif  // SERIALIZE_CPP20

// -- C++20: 鍓嶇疆澹版槑 (concepts 闇€瑕佸紩鐢?serializer/deserializer) --
#if defined(SERIALIZE_CPP20)
namespace serialize {
class serializer;
class deserializer;
}  // namespace serialize

#endif  // SERIALIZE_CPP20

// -- C++17: if constexpr 杈呭姪 (涔熷彲鍦?C++20 涓娇鐢? --
#if defined(SERIALIZE_CPP17) || defined(SERIALIZE_CPP20)
#    define SERIALIZE_IF_CONSTEXPR if constexpr
#else
#    define SERIALIZE_IF_CONSTEXPR if
#endif

// 鍘嬬缉绠楁硶鎺ュ彛
#ifdef SERIALIZE_COMPRESS
namespace serialize {
inline size_t compress( const char* src,
                        size_t src_len,
                        char* dst,
                        size_t dst_len )
{
    if ( src_len == 0 || dst_len < src_len )
    {
        return 0;
    }
    size_t pos = 0;
    size_t i   = 0;
    while ( i < src_len )
    {
        char c       = src[ i ];
        size_t count = 1;
        while ( i + count < src_len && src[ i + count ] == c && count < 255 )
        {
            count++;
        }
        if ( pos + 2 > dst_len )
        {
            return 0;
        }
        dst[ pos++ ] = static_cast<char>( count );
        dst[ pos++ ] = c;
        i += count;
    }
    return pos;
}

inline size_t decompress( const char* src,
                          size_t src_len,
                          char* dst,
                          size_t dst_len )
{
    if ( src_len == 0 )
    {
        return 0;
    }
    size_t pos = 0;
    size_t i   = 0;
    while ( i < src_len )
    {
        size_t count = static_cast<unsigned char>( src[ i++ ] );
        char c       = src[ i++ ];
        if ( pos + count > dst_len )
        {
            return 0;
        }
        for ( size_t j = 0; j < count; j++ )
        {
            dst[ pos++ ] = c;
        }
    }
    return pos;
}
}  // namespace serialize
#endif

// 搴忓垪鍖栫紦鍐插尯
namespace serialize {
class buffer
{
public:
    buffer()
        : data_( nullptr )
        , size_( 0 )
        , capacity_( 0 )
    {
    }

    ~buffer() { clear(); }

    buffer( const buffer& other )
        : data_( nullptr )
        , size_( 0 )
        , capacity_( 0 )
    {
        assign( other.data_, other.size_ );
    }

    buffer& operator=( const buffer& other )
    {
        if ( this != &other )
        {
            assign( other.data_, other.size_ );
        }
        return *this;
    }

#ifdef SERIALIZE_CPP03
    buffer( buffer& other )
        : data_( nullptr )
        , size_( 0 )
        , capacity_( 0 )
    {
        swap( *this, other );
    }

    buffer& operator=( buffer& other )
    {
        swap( *this, other );
        return *this;
    }

    static void swap( buffer& a, buffer& b )
    {
        char* temp_data      = a.data_;
        size_t temp_size     = a.size_;
        size_t temp_capacity = a.capacity_;
        a.data_              = b.data_;
        a.size_              = b.size_;
        a.capacity_          = b.capacity_;
        b.data_              = temp_data;
        b.size_              = temp_size;
        b.capacity_          = temp_capacity;
    }
#else
    buffer( buffer&& other ) noexcept
        : data_( other.data_ )
        , size_( other.size_ )
        , capacity_( other.capacity_ )
    {
        other.data_     = nullptr;
        other.size_     = 0;
        other.capacity_ = 0;
    }

    buffer& operator=( buffer&& other ) noexcept
    {
        if ( this != &other )
        {
            clear();
            data_           = other.data_;
            size_           = other.size_;
            capacity_       = other.capacity_;
            other.data_     = nullptr;
            other.size_     = 0;
            other.capacity_ = 0;
        }
        return *this;
    }
#endif

    void clear()
    {
        if ( data_ )
        {
            std::free( data_ );
            data_ = nullptr;
        }
        size_     = 0;
        capacity_ = 0;
    }

    void reserve( size_t new_capacity )
    {
        if ( new_capacity > capacity_ )
        {
            char* new_data =
                static_cast<char*>( std::realloc( data_, new_capacity ) );
            if ( new_data )
            {
                data_     = new_data;
                capacity_ = new_capacity;
            }
        }
    }

    void append( const char* src, size_t len )
    {
        if ( size_ + len > capacity_ )
        {
            reserve( ( size_ + len ) * 2 );
        }
        std::memcpy( data_ + size_, src, len );
        size_ += len;
    }

    void append( const std::string& str ) { append( str.c_str(), str.size() ); }

    template <typename T>
    void append( const T& value )
    {
        append( reinterpret_cast<const char*>( &value ), sizeof( T ) );
    }

    const char* data() const { return data_; }

    size_t size() const { return size_; }

    size_t capacity() const { return capacity_; }

private:
    void assign( const char* src, size_t len )
    {
        clear();
        if ( len > 0 )
        {
            reserve( len );
            std::memcpy( data_, src, len );
            size_ = len;
        }
    }

    char* data_;
    size_t size_;
    size_t capacity_;
};
}  // namespace serialize

// 搴忓垪鍖栧櫒鍩虹被
namespace serialize {
class serializer
{
public:
    virtual ~serializer() {}

    //---------------------------------------------------------------------
    // 閫氱敤妯℃澘 (鍏ㄧ増鏈?: 榛樿瀹炵幇涓哄钩鍑℃嫹璐?+ 鍏佽閫氳繃鐗瑰寲娉ㄥ叆鑷畾涔夎涓?
    // C++20: 鍐呴儴閫氳繃 concepts dispatch 鑷姩閫夋嫨璺緞
    // C++17-: 鐩存帴 memcpy
    //---------------------------------------------------------------------
    template <typename T>
    void serialize( const T& value )
    {
#if defined(SERIALIZE_CPP20)
        // C++20: 閫氳繃 concept dispatch 閫夋嫨瀹炵幇
        detail::serialize_dispatch( *this, value );
#else
        // C++17-: 榛樿骞冲嚒鎷疯礉
        buf_.append( value );
#endif
    }

#if defined(SERIALIZE_CPP20)
    // 鍐呴儴杈呭姪: 鐩存帴杩藉姞鍘熷鏁版嵁 (渚?concepts dispatch 浣跨敤)
    void append_raw( const void* data, size_t len )
    {
        buf_.append( static_cast<const char*>( data ), len );
    }

    template <typename T>
    void append_raw( const T& value )
    {
        buf_.append( value );
    }
#endif

    // -- string 搴忓垪鍖?--
    void serialize( const std::string& str )
    {
        size_t len = str.size();
        serialize( len );
        buf_.append( str );
    }

    // -- vector 搴忓垪鍖?--
    template <typename T>
    void serialize( const std::vector<T>& vec )
    {
        size_t size = vec.size();
        serialize( size );
        for ( size_t i = 0; i < size; i++ )
        {
            serialize( vec[ i ] );
        }
    }

    // -- map 搴忓垪鍖?(鏍规嵁鐗堟湰浣跨敤涓嶅悓鐨勮凯浠ｆ柟寮? --
    template <typename K, typename V>
    void serialize( const std::map<K, V>& mp )
    {
        size_t size = mp.size();
        serialize( size );
#if defined(SERIALIZE_CPP03) || defined(SERIALIZE_MSVC2010)
        for ( typename std::map<K, V>::const_iterator it = mp.begin();
              it != mp.end();
              ++it )
        {
            serialize( it->first );
            serialize( it->second );
        }
#else
        for ( const auto& pair : mp )
        {
            serialize( pair.first );
            serialize( pair.second );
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
    deserializer( const char* data, size_t size )
        : data_( data )
        , size_( size )
        , pos_( 0 )
    {
    }

    //---------------------------------------------------------------------
    // 閫氱敤妯℃澘 (鍏ㄧ増鏈?: 榛樿瀹炵幇涓哄钩鍑℃嫹璐?+ 鍏佽閫氳繃鐗瑰寲娉ㄥ叆鑷畾涔夎涓?
    // C++20: 鍐呴儴閫氳繃 concepts dispatch 鑷姩閫夋嫨璺緞
    // C++17-: 鐩存帴 memcpy
    //---------------------------------------------------------------------
    template <typename T>
    bool deserialize( T& value )
    {
#if defined(SERIALIZE_CPP20)
        // C++20: 閫氳繃 concept dispatch 閫夋嫨瀹炵幇
        return detail::deserialize_dispatch( *this, value );
#else
        // C++17-: 榛樿骞冲嚒鎷疯礉
        if ( pos_ + sizeof( T ) > size_ )
        {
            return false;
        }
        std::memcpy( &value, data_ + pos_, sizeof( T ) );
        pos_ += sizeof( T );
        return true;
#endif
    }

#if defined(SERIALIZE_CPP20)
    // 鍐呴儴杈呭姪: 鐩存帴璇诲彇鍘熷鏁版嵁 (渚?concepts dispatch 浣跨敤)
    bool read_raw( void* dst, size_t len )
    {
        if ( pos_ + len > size_ )
        {
            return false;
        }
        std::memcpy( dst, data_ + pos_, len );
        pos_ += len;
        return true;
    }
#endif

    bool deserialize( std::string& str )
    {
        size_t len;
        if ( !deserialize( len ) )
        {
            return false;
        }
        if ( pos_ + len > size_ )
        {
            return false;
        }
        str.assign( data_ + pos_, len );
        pos_ += len;
        return true;
    }

    template <typename T>
    bool deserialize( std::vector<T>& vec )
    {
        size_t size;
        if ( !deserialize( size ) )
        {
            return false;
        }
        vec.resize( size );
        for ( size_t i = 0; i < size; i++ )
        {
            if ( !deserialize( vec[ i ] ) )
            {
                return false;
            }
        }
        return true;
    }

    template <typename K, typename V>
    bool deserialize( std::map<K, V>& mp )
    {
        size_t size;
        if ( !deserialize( size ) )
        {
            return false;
        }
        mp.clear();
        for ( size_t i = 0; i < size; i++ )
        {
            K key;
            V value;
            if ( !deserialize( key ) || !deserialize( value ) )
            {
                return false;
            }
            mp[ key ] = value;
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
// C++20: concept dispatch 鍑芥暟瀹炵幇
// (蹇呴』鍦?serializer 鍜?deserializer 瀹屾暣瀹氫箟涔嬪悗)
//=============================================================================
#if defined(SERIALIZE_CPP20)
namespace serialize {
namespace detail {

// concept: 鍙钩鍑℃嫹璐濈殑绫诲瀷 (鍙洿鎺?memcpy)
template <typename T>
concept trivially_serializable = std::is_trivially_copyable_v<T>;

// concept: 鏈?serialize/deserialize 鎴愬憳鍑芥暟鐨勭被鍨?
template <typename T>
concept has_member_serialize = requires( const T& obj, serializer& ser ) {
    { obj.serialize( ser ) } -> std::same_as<void>;
};

template <typename T>
concept has_member_deserialize = requires( T& obj, deserializer& deser ) {
    { obj.deserialize( deser ) } -> std::same_as<bool>;
};

template <typename T>
concept user_serializable = has_member_serialize<T> && has_member_deserialize<T>;

// -- serialize dispatch --
template <typename T>
void serialize_dispatch( serializer& ser, const T& obj )
    requires user_serializable<T>
{
    obj.serialize( ser );
}

template <typename T>
void serialize_dispatch( serializer& ser, const T& obj )
    requires( !user_serializable<T> && trivially_serializable<T> )
{
    ser.append_raw( obj );
}

// -- deserialize dispatch --
template <typename T>
bool deserialize_dispatch( deserializer& deser, T& obj )
    requires user_serializable<T>
{
    return obj.deserialize( deser );
}

// 鍘嬬缉绠楁硶鎺ュ彛
#ifdef SERIALIZE_COMPRESS
namespace serialize {
#endif


template <typename T>
bool deserialize_dispatch( deserializer& deser, T& obj )
    requires( !user_serializable<T> && trivially_serializable<T> )
{
    return deser.read_raw( &obj, sizeof( T ) );
}

}  // namespace detail
}  // namespace serialize
#endif  // SERIALIZE_CPP20
bool unpack( deserializer& deser, T& obj )
{
    return deser.deserialize( obj );
}

//=============================================================================
// 楂樼骇渚挎嵎 API
//=============================================================================

// -- 搴忓垪鍖栧埌 std::vector --
template <typename T>
bool serialize_to_vector( const T& obj, std::vector<char>& out )
{
    try {
        serializer ser;
        ser.serialize( obj );
        const buffer& buf = ser.get_buffer();
        out.resize( buf.size() );
        std::memcpy( out.data(), buf.data(), buf.size() );
        return true;
    } catch (...) {
        return false;
    }
}

// -- 浠?std::vector 鍙嶅簭鍒楀寲 --
template <typename T>
bool deserialize_from_vector( T& obj, const std::vector<char>& in )
{
    if ( in.empty() ) {
        return false;
    }
    deserializer deser( in.data(), in.size() );
    return deser.deserialize( obj );
}

//=============================================================================
// C++20: 鍩轰簬 std::span 鐨勯浂鎷疯礉 API
//=============================================================================
#if defined(SERIALIZE_CPP20)

// -- 搴忓垪鍖栧埌 std::span<char> (闆舵嫹璐濊鍥? --
template <typename T>
bool serialize_to_span( const T& obj, std::span<char> out, size_t& out_size )
{
    try {
        serializer ser;
        ser.serialize( obj );
        const buffer& buf = ser.get_buffer();
        out_size = buf.size();

        if ( out.size() < out_size ) {
            return false;
        }

        std::memcpy( out.data(), buf.data(), out_size );
        return true;
    } catch (...) {
        return false;
    }
}

// -- 浠?std::span<const char> 鍙嶅簭鍒楀寲 (闆舵嫹璐濊鍥? --
template <typename T>
bool deserialize_from_span( T& obj, std::span<const char> in )
{
    if ( in.empty() ) {
        return false;
    }
    deserializer deser( in.data(), in.size() );
    return deser.deserialize( obj );
}

// -- 搴忓垪鍖?std::vector<T> 鍒?std::span --
template <typename T>
bool serialize_vector_to_span( const std::vector<T>& vec,
                               std::span<char> out,
                               size_t& out_size )
{
    try {
        serializer ser;
        ser.serialize( vec );
        const buffer& buf = ser.get_buffer();
        out_size = buf.size();

        if ( out.size() < out_size ) {
            return false;
        }

        std::memcpy( out.data(), buf.data(), out_size );
        return true;
    } catch (...) {
        return false;
    }
}

// -- 浠?std::span<const char> 鍙嶅簭鍒楀寲 std::vector<T> --
template <typename T>
bool deserialize_span_to_vector( std::vector<T>& vec,
                                 std::span<const char> in )
{
    if ( in.empty() ) {
        return false;
    }
    deserializer deser( in.data(), in.size() );
    return deser.deserialize( vec );
}

#endif  // SERIALIZE_CPP20

//=============================================================================
// 浼犵粺鎸囬拡+澶у皬 API (鍏ㄧ増鏈€氱敤)
//=============================================================================

// -- 搴忓垪鍖栧埌澶栭儴 buffer --
template <typename T>
bool serialize_to_buffer( const T& obj, char* buf, size_t buf_size, size_t& out_size )
{
    try {
        serializer ser;
        ser.serialize( obj );
        const buffer& src_buf = ser.get_buffer();
        out_size = src_buf.size();
        
        if ( buf_size < out_size ) {
            return false;
        }
        
        std::memcpy( buf, src_buf.data(), out_size );
        return true;
    } catch (...) {
        return false;
    }
}

// -- 浠庡閮?buffer 鍙嶅簭鍒楀寲 --
template <typename T>
bool deserialize_from_buffer( T& obj, const char* buf, size_t buf_size )
{
    if ( buf == nullptr || buf_size == 0 ) {
        return false;
    }
    deserializer deser( buf, buf_size );
    return deser.deserialize( obj );
}

// -- 搴忓垪鍖?std::vector 鍒板閮?buffer --
template <typename T>
bool serialize_vector_to_buffer( const std::vector<T>& vec, char* buf, size_t buf_size, size_t& out_size )
{
    try {
        serializer ser;
        ser.serialize( vec );
        const buffer& src_buf = ser.get_buffer();
        out_size = src_buf.size();
        
        if ( buf_size < out_size ) {
            return false;
        }
        
        std::memcpy( buf, src_buf.data(), out_size );
        return true;
    } catch (...) {
        return false;
    }
}

// -- 浠庡閮?buffer 鍙嶅簭鍒楀寲 std::vector --
template <typename T>
bool deserialize_buffer_to_vector( std::vector<T>& vec, const char* buf, size_t buf_size )
{
    if ( buf == nullptr || buf_size == 0 ) {
        return false;
    }
    deserializer deser( buf, buf_size );
    return deser.deserialize( vec );
}

//=============================================================================
// 绠€鍖栫増 write/read API (鐩存帴浣跨敤锛屾棤闇€鍒涘缓瀵硅薄)
//=============================================================================

// -- vector<char> 鐗堟湰 --
template <typename T>
bool write(const T& obj, std::vector<char>& out) {
    return serialize_to_vector(obj, out);
}

template <typename T>
bool read(T& obj, const std::vector<char>& in) {
    return deserialize_from_vector(obj, in);
}

// -- 鎸囬拡+澶у皬鐗堟湰 --
template <typename T>
bool write(const T& obj, char* buf, size_t buf_size, size_t& out_size) {
    return serialize_to_buffer(obj, buf, buf_size, out_size);
}

template <typename T>
bool read(T& obj, const char* buf, size_t buf_size) {
    return deserialize_from_buffer(obj, buf, buf_size);
}

// -- vector 鎸囬拡+澶у皬鐗堟湰 --
template <typename T>
bool write(const std::vector<T>& vec, char* buf, size_t buf_size, size_t& out_size) {
    return serialize_vector_to_buffer(vec, buf, buf_size, out_size);
}

template <typename T>
bool read(std::vector<T>& vec, const char* buf, size_t buf_size) {
    return deserialize_buffer_to_vector(vec, buf, buf_size);
}

//=============================================================================
// C++20: std::span 鐗堟湰鐨?write/read
//=============================================================================
#if defined(SERIALIZE_CPP20)

template <typename T>
bool write(const T& obj, std::span<char> out, size_t& out_size) {
    return serialize_to_span(obj, out, out_size);
}

template <typename T>
bool read(T& obj, std::span<const char> in) {
    return deserialize_from_span(obj, in);
}

template <typename T>
bool write(const std::vector<T>& vec, std::span<char> out, size_t& out_size) {
    return serialize_vector_to_span(vec, out, out_size);
}

template <typename T>
bool read(std::vector<T>& vec, std::span<const char> in) {
    return deserialize_span_to_vector(vec, in);
}

#endif  // SERIALIZE_CPP20

//=============================================================================
// 鑾峰彇搴忓垪鍖栧ぇ灏?
//=============================================================================
template <typename T>
size_t size_of(const T& obj) {
    try {
        serializer ser;
        ser.serialize(obj);
        return ser.get_buffer().size();
    } catch (...) {
        return 0;
    }
}

template <typename T>
size_t size_of(const std::vector<T>& vec) {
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
        : compressed_( false )
        , original_size_( 0 )
    {
    }

    buffer& data() { return buf_; }

    const buffer& data() const { return buf_; }

    bool is_compressed() const { return compressed_; }

    void to_buffer( buffer& out ) const
    {
        out.append( compressed_ );
        if ( compressed_ )
        {
            size_t orig_size = original_size_;
            out.append( orig_size );
        }
        out.append( buf_.data(), buf_.size() );
    }

    bool from_buffer( const buffer& in )
    {
        if ( in.size() < 1 )
        {
            return false;
        }

        compressed_ = static_cast<bool>( in.data()[ 0 ] );
        size_t pos  = 1;

        if ( compressed_ )
        {
            if ( pos + sizeof( size_t ) > in.size() )
            {
                return false;
            }
            std::memcpy( &original_size_, in.data() + pos, sizeof( size_t ) );
            pos += sizeof( size_t );
        }

        buf_.clear();
        buf_.append( in.data() + pos, in.size() - pos );
        return true;
    }

    bool compress_data()
    {
#ifdef SERIALIZE_COMPRESS
        if ( compressed_ )
        {
            return true;
        }

        original_size_ = buf_.size();
        if ( original_size_ == 0 )
        {
            return true;
        }

        buffer compressed_buf;
        compressed_buf.reserve( buf_.size() );

        size_t compressed_size = compress( buf_.data(),
                                           buf_.size(),
                                           compressed_buf.data(),
                                           compressed_buf.capacity() );
        if ( compressed_size == 0 )
        {
            return false;
        }

        buffer temp;
        temp.append( compressed_buf.data(), compressed_size );
        buf_.swap( temp );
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
        if ( !compressed_ )
        {
            return true;
        }

        buffer decompressed_buf;
        decompressed_buf.reserve( original_size_ );

        size_t decompressed_size = decompress( buf_.data(),
                                               buf_.size(),
                                               decompressed_buf.data(),
                                               decompressed_buf.capacity() );
        if ( decompressed_size == 0 || decompressed_size != original_size_ )
        {
            return false;
        }

        buffer temp;
        temp.append( decompressed_buf.data(), decompressed_size );
        buf_.swap( temp );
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

#define SERIALIZE_MEMBER( ser, obj, member ) ser.serialize( ( obj ).member )
#define DESERIALIZE_MEMBER( deser, obj, member ) \
    deser.deserialize( ( obj ).member )

#define SERIALIZE_STRUCT( ser, obj ) \
    do                               \
    {                                \
        SERIALIZE_BODY( ser, obj )   \
    }                                \
    while ( 0 )

#define DESERIALIZE_STRUCT( deser, obj ) \
    do                                   \
    {                                    \
        DESERIALIZE_BODY( deser, obj )   \
    }                                    \
    while ( 0 )

#define SERIALIZE_BEGIN( name ) \
    struct name                 \
    {
#define SERIALIZE_END( name )                          \
    void serialize( serialize::serializer& ser ) const \
    {                                                  \
        SERIALIZE_BODY( ser, *this );                  \
    }                                                  \
    bool deserialize( serialize::deserializer& deser ) \
    {                                                  \
        return DESERIALIZE_BODY_RET( deser, *this );   \
    }                                                  \
    }                                                  \
    ;

#define SERIALIZE_MEM( type, name ) type name;
#define SERIALIZE_MEM_BODY( name )  SERIALIZE_MEMBER( ser, obj, name );
#define DESERIALIZE_MEM_BODY( name )               \
    if ( !DESERIALIZE_MEMBER( deser, obj, name ) ) \
    {                                              \
        return false;                              \
    }

#define SERIALIZE_BODY( ser, obj )
#define DESERIALIZE_BODY( deser, obj )
#define DESERIALIZE_BODY_RET( deser, obj ) ( true )

//=============================================================================
// 澶栭儴搴忓垪鍖栧畯瀹氫箟锛屾敮鎸佸湪缁撴瀯浣撳閮ㄥ０鏄庡簭鍒楀寲
//
// 閫氳繃妯℃澘鍏ㄧ壒鍖栧疄鐜帮紝鍏ㄧ増鏈粺涓€ (C++03 ~ C++20)銆?
// C++20 涓嬪叏鐗瑰寲浼樺厛浜?concepts dispatch锛屾垚鍛橀€掑綊璋冪敤浠嶈蛋 dispatch銆?
//
// 鎻愪緵涓ょ椋庢牸:
//   XSER_OUT( Type, member1, member2, ... )  鈥?鑷姩閫傞厤浠绘剰鏁伴噺鎴愬憳
//   _SERIALIZE / _SERIALIZE2 / ...            鈥?鍏煎鏃у啓娉曪紝鍐呴儴濮旀墭缁?XSER_OUT
//=============================================================================

//---------------------------------------------------------------------
// 寰幆瀹忓睍寮€鍩虹璁炬柦: 鏀寔鏈€澶?32 涓垚鍛?
// 閲囩敤 xpack 椋庢牸鐨?"灞曞紑瀹?鈫?鍙傛暟娑堣垂" 妯″紡锛屽吋瀹?MSVC 棰勫鐞嗗櫒
// 鍘熺悊: 鍏堝皢鎴愬憳鍒楄〃鎵撳寘涓轰竴涓€楀彿琛ㄨ揪寮忎紶缁欏睍寮€瀹忥紝鐢卞睍寮€瀹忓唴閮ㄦ秷璐?
//---------------------------------------------------------------------

//---------------------------------------------------------------------
// 澶栭儴搴忓垪鍖栧畯: XSER_OUT(Type, member1, member2, ...)
//
// 浣跨敤鍙傛暟璁℃暟鑷姩閫夋嫨瀵瑰簲鐨勫睍寮€瀹忥紝鍏煎鎵€鏈夌紪璇戝櫒 (MSVC/GCC/Clang)銆?
// 鍘熺悊: 灏?__VA_ARGS__ 涓庨€嗗簭鏁板瓧搴忓垪鎷兼帴锛屼粠搴忓垪涓彇绗?N 涓€煎緱鍒板弬鏁颁釜鏁般€?
//       閫氳繃 MSVC 鍏煎鐨?EXPAND 鎶€宸х‘淇濇纭睍寮€銆?
//---------------------------------------------------------------------

// 鍙傛暟璁℃暟: N 涓弬鏁?+ 閫嗗簭搴忓垪 鈫?绗?N 涓綅缃殑鍊兼伆濂芥槸 N
#define XS_NARG(...)  XS_NARG_(__VA_ARGS__, 32,31,30,29,28,27,26,25,24,23,22,21,20,19,18,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,0)
#define XS_NARG_(...)  XS_ARG_N(__VA_ARGS__)
#define XS_ARG_N( \
     _1, _2, _3, _4, _5, _6, _7, _8, _9,_10, \
    _11,_12,_13,_14,_15,_16,_17,_18,_19,_20, \
    _21,_22,_23,_24,_25,_26,_27,_28,_29,_30, \
    _31,_32, N, ...) N

// XS_CONCAT: 瀹忔嫾鎺?
#define XS_CONCAT(a, b)   XS_CONCAT_(a, b)
#define XS_CONCAT_(a, b)  a ## b

// 寮哄埗 MSVC 灞曞紑 __VA_ARGS__
#define XS_EXPAND(...)  __VA_ARGS__

// XSER_OUT_SER / XSER_OUT_DESER: 灞曞紑 N 涓垚鍛樼殑搴忓垪鍖?鍙嶅簭鍒楀寲浠ｇ爜
// 閫氳繃 XS_EXPAND + 涓棿瀹忕‘淇?MSVC 姝ｇ‘灞曞紑
#define XSER_OUT_SER(N, Type, ...)   XS_CONCAT(XS_SER_, N)(__VA_ARGS__)
#define XSER_OUT_DESER(N, Type, ...) XS_CONCAT(XS_DESER_, N)(__VA_ARGS__)

// XSER_OUT: 鑷姩璁℃暟 鈫?璋冨害
// 涓ゅ眰闂存帴璋冪敤锛岀‘淇?MSVC 鍏堝睍寮€ XS_NARG 鍐嶄紶缁?XSER_OUT_SER/DESER
#define XSER_OUT(Type, ...) \
    XSER_OUT_IMPL(XS_NARG(__VA_ARGS__), Type, __VA_ARGS__)
#define XSER_OUT_IMPL(N, Type, ...)                                   \
    template <> void serialize::serializer::serialize(const Type& obj) { \
        XS_EXPAND(XSER_OUT_SER(N, Type, __VA_ARGS__))                  \
    }                                                                   \
    template <> bool serialize::deserializer::deserialize(Type& obj) {  \
        XS_EXPAND(XSER_OUT_DESER(N, Type, __VA_ARGS__))                \
        return true;                                                    \
    }

//---------------------------------------------------------------------
// 棰勫畾涔夌殑 1~32 鎴愬憳灞曞紑瀹?(XS_SER_N / XS_DESER_N)
//---------------------------------------------------------------------
#define XS_SER_1(m1)       this->serialize(obj.m1);
#define XS_SER_2(m1,m2)    this->serialize(obj.m1); this->serialize(obj.m2);
#define XS_SER_3(m1,m2,m3) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3);
#define XS_SER_4(m1,m2,m3,m4) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4);
#define XS_SER_5(m1,m2,m3,m4,m5) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5);
#define XS_SER_6(m1,m2,m3,m4,m5,m6) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6);
#define XS_SER_7(m1,m2,m3,m4,m5,m6,m7) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7);
#define XS_SER_8(m1,m2,m3,m4,m5,m6,m7,m8) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8);
#define XS_SER_9(m1,m2,m3,m4,m5,m6,m7,m8,m9) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9);
#define XS_SER_10(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10);
#define XS_SER_11(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11);
#define XS_SER_12(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12);
#define XS_SER_13(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12); this->serialize(obj.m13);
#define XS_SER_14(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12); this->serialize(obj.m13); this->serialize(obj.m14);
#define XS_SER_15(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12); this->serialize(obj.m13); this->serialize(obj.m14); this->serialize(obj.m15);
#define XS_SER_16(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12); this->serialize(obj.m13); this->serialize(obj.m14); this->serialize(obj.m15); this->serialize(obj.m16);
#define XS_SER_17(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12); this->serialize(obj.m13); this->serialize(obj.m14); this->serialize(obj.m15); this->serialize(obj.m16); this->serialize(obj.m17);
#define XS_SER_18(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12); this->serialize(obj.m13); this->serialize(obj.m14); this->serialize(obj.m15); this->serialize(obj.m16); this->serialize(obj.m17); this->serialize(obj.m18);
#define XS_SER_19(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12); this->serialize(obj.m13); this->serialize(obj.m14); this->serialize(obj.m15); this->serialize(obj.m16); this->serialize(obj.m17); this->serialize(obj.m18); this->serialize(obj.m19);
#define XS_SER_20(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12); this->serialize(obj.m13); this->serialize(obj.m14); this->serialize(obj.m15); this->serialize(obj.m16); this->serialize(obj.m17); this->serialize(obj.m18); this->serialize(obj.m19); this->serialize(obj.m20);
#define XS_SER_21(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12); this->serialize(obj.m13); this->serialize(obj.m14); this->serialize(obj.m15); this->serialize(obj.m16); this->serialize(obj.m17); this->serialize(obj.m18); this->serialize(obj.m19); this->serialize(obj.m20); this->serialize(obj.m21);
#define XS_SER_22(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12); this->serialize(obj.m13); this->serialize(obj.m14); this->serialize(obj.m15); this->serialize(obj.m16); this->serialize(obj.m17); this->serialize(obj.m18); this->serialize(obj.m19); this->serialize(obj.m20); this->serialize(obj.m21); this->serialize(obj.m22);
#define XS_SER_23(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12); this->serialize(obj.m13); this->serialize(obj.m14); this->serialize(obj.m15); this->serialize(obj.m16); this->serialize(obj.m17); this->serialize(obj.m18); this->serialize(obj.m19); this->serialize(obj.m20); this->serialize(obj.m21); this->serialize(obj.m22); this->serialize(obj.m23);
#define XS_SER_24(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23,m24) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12); this->serialize(obj.m13); this->serialize(obj.m14); this->serialize(obj.m15); this->serialize(obj.m16); this->serialize(obj.m17); this->serialize(obj.m18); this->serialize(obj.m19); this->serialize(obj.m20); this->serialize(obj.m21); this->serialize(obj.m22); this->serialize(obj.m23); this->serialize(obj.m24);
#define XS_SER_25(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23,m24,m25) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12); this->serialize(obj.m13); this->serialize(obj.m14); this->serialize(obj.m15); this->serialize(obj.m16); this->serialize(obj.m17); this->serialize(obj.m18); this->serialize(obj.m19); this->serialize(obj.m20); this->serialize(obj.m21); this->serialize(obj.m22); this->serialize(obj.m23); this->serialize(obj.m24); this->serialize(obj.m25);
#define XS_SER_26(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23,m24,m25,m26) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12); this->serialize(obj.m13); this->serialize(obj.m14); this->serialize(obj.m15); this->serialize(obj.m16); this->serialize(obj.m17); this->serialize(obj.m18); this->serialize(obj.m19); this->serialize(obj.m20); this->serialize(obj.m21); this->serialize(obj.m22); this->serialize(obj.m23); this->serialize(obj.m24); this->serialize(obj.m25); this->serialize(obj.m26);
#define XS_SER_27(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23,m24,m25,m26,m27) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12); this->serialize(obj.m13); this->serialize(obj.m14); this->serialize(obj.m15); this->serialize(obj.m16); this->serialize(obj.m17); this->serialize(obj.m18); this->serialize(obj.m19); this->serialize(obj.m20); this->serialize(obj.m21); this->serialize(obj.m22); this->serialize(obj.m23); this->serialize(obj.m24); this->serialize(obj.m25); this->serialize(obj.m26); this->serialize(obj.m27);
#define XS_SER_28(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23,m24,m25,m26,m27,m28) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12); this->serialize(obj.m13); this->serialize(obj.m14); this->serialize(obj.m15); this->serialize(obj.m16); this->serialize(obj.m17); this->serialize(obj.m18); this->serialize(obj.m19); this->serialize(obj.m20); this->serialize(obj.m21); this->serialize(obj.m22); this->serialize(obj.m23); this->serialize(obj.m24); this->serialize(obj.m25); this->serialize(obj.m26); this->serialize(obj.m27); this->serialize(obj.m28);
#define XS_SER_29(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23,m24,m25,m26,m27,m28,m29) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12); this->serialize(obj.m13); this->serialize(obj.m14); this->serialize(obj.m15); this->serialize(obj.m16); this->serialize(obj.m17); this->serialize(obj.m18); this->serialize(obj.m19); this->serialize(obj.m20); this->serialize(obj.m21); this->serialize(obj.m22); this->serialize(obj.m23); this->serialize(obj.m24); this->serialize(obj.m25); this->serialize(obj.m26); this->serialize(obj.m27); this->serialize(obj.m28); this->serialize(obj.m29);
#define XS_SER_30(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23,m24,m25,m26,m27,m28,m29,m30) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12); this->serialize(obj.m13); this->serialize(obj.m14); this->serialize(obj.m15); this->serialize(obj.m16); this->serialize(obj.m17); this->serialize(obj.m18); this->serialize(obj.m19); this->serialize(obj.m20); this->serialize(obj.m21); this->serialize(obj.m22); this->serialize(obj.m23); this->serialize(obj.m24); this->serialize(obj.m25); this->serialize(obj.m26); this->serialize(obj.m27); this->serialize(obj.m28); this->serialize(obj.m29); this->serialize(obj.m30);
#define XS_SER_31(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23,m24,m25,m26,m27,m28,m29,m30,m31) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12); this->serialize(obj.m13); this->serialize(obj.m14); this->serialize(obj.m15); this->serialize(obj.m16); this->serialize(obj.m17); this->serialize(obj.m18); this->serialize(obj.m19); this->serialize(obj.m20); this->serialize(obj.m21); this->serialize(obj.m22); this->serialize(obj.m23); this->serialize(obj.m24); this->serialize(obj.m25); this->serialize(obj.m26); this->serialize(obj.m27); this->serialize(obj.m28); this->serialize(obj.m29); this->serialize(obj.m30); this->serialize(obj.m31);
#define XS_SER_32(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23,m24,m25,m26,m27,m28,m29,m30,m31,m32) this->serialize(obj.m1); this->serialize(obj.m2); this->serialize(obj.m3); this->serialize(obj.m4); this->serialize(obj.m5); this->serialize(obj.m6); this->serialize(obj.m7); this->serialize(obj.m8); this->serialize(obj.m9); this->serialize(obj.m10); this->serialize(obj.m11); this->serialize(obj.m12); this->serialize(obj.m13); this->serialize(obj.m14); this->serialize(obj.m15); this->serialize(obj.m16); this->serialize(obj.m17); this->serialize(obj.m18); this->serialize(obj.m19); this->serialize(obj.m20); this->serialize(obj.m21); this->serialize(obj.m22); this->serialize(obj.m23); this->serialize(obj.m24); this->serialize(obj.m25); this->serialize(obj.m26); this->serialize(obj.m27); this->serialize(obj.m28); this->serialize(obj.m29); this->serialize(obj.m30); this->serialize(obj.m31); this->serialize(obj.m32);

#define XS_DESER_1(m1)       if(!this->deserialize(obj.m1))return false;
#define XS_DESER_2(m1,m2)    if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false;
#define XS_DESER_3(m1,m2,m3) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false;
#define XS_DESER_4(m1,m2,m3,m4) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false;
#define XS_DESER_5(m1,m2,m3,m4,m5) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false;
#define XS_DESER_6(m1,m2,m3,m4,m5,m6) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false;
#define XS_DESER_7(m1,m2,m3,m4,m5,m6,m7) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false;
#define XS_DESER_8(m1,m2,m3,m4,m5,m6,m7,m8) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false;
#define XS_DESER_9(m1,m2,m3,m4,m5,m6,m7,m8,m9) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false;
#define XS_DESER_10(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false;
#define XS_DESER_11(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false;
#define XS_DESER_12(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false;
#define XS_DESER_13(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false; if(!this->deserialize(obj.m13))return false;
#define XS_DESER_14(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false; if(!this->deserialize(obj.m13))return false; if(!this->deserialize(obj.m14))return false;
#define XS_DESER_15(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false; if(!this->deserialize(obj.m13))return false; if(!this->deserialize(obj.m14))return false; if(!this->deserialize(obj.m15))return false;
#define XS_DESER_16(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false; if(!this->deserialize(obj.m13))return false; if(!this->deserialize(obj.m14))return false; if(!this->deserialize(obj.m15))return false; if(!this->deserialize(obj.m16))return false;
#define XS_DESER_17(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false; if(!this->deserialize(obj.m13))return false; if(!this->deserialize(obj.m14))return false; if(!this->deserialize(obj.m15))return false; if(!this->deserialize(obj.m16))return false; if(!this->deserialize(obj.m17))return false;
#define XS_DESER_18(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false; if(!this->deserialize(obj.m13))return false; if(!this->deserialize(obj.m14))return false; if(!this->deserialize(obj.m15))return false; if(!this->deserialize(obj.m16))return false; if(!this->deserialize(obj.m17))return false; if(!this->deserialize(obj.m18))return false;
#define XS_DESER_19(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false; if(!this->deserialize(obj.m13))return false; if(!this->deserialize(obj.m14))return false; if(!this->deserialize(obj.m15))return false; if(!this->deserialize(obj.m16))return false; if(!this->deserialize(obj.m17))return false; if(!this->deserialize(obj.m18))return false; if(!this->deserialize(obj.m19))return false;
#define XS_DESER_20(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false; if(!this->deserialize(obj.m13))return false; if(!this->deserialize(obj.m14))return false; if(!this->deserialize(obj.m15))return false; if(!this->deserialize(obj.m16))return false; if(!this->deserialize(obj.m17))return false; if(!this->deserialize(obj.m18))return false; if(!this->deserialize(obj.m19))return false; if(!this->deserialize(obj.m20))return false;
#define XS_DESER_21(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false; if(!this->deserialize(obj.m13))return false; if(!this->deserialize(obj.m14))return false; if(!this->deserialize(obj.m15))return false; if(!this->deserialize(obj.m16))return false; if(!this->deserialize(obj.m17))return false; if(!this->deserialize(obj.m18))return false; if(!this->deserialize(obj.m19))return false; if(!this->deserialize(obj.m20))return false; if(!this->deserialize(obj.m21))return false;
#define XS_DESER_22(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false; if(!this->deserialize(obj.m13))return false; if(!this->deserialize(obj.m14))return false; if(!this->deserialize(obj.m15))return false; if(!this->deserialize(obj.m16))return false; if(!this->deserialize(obj.m17))return false; if(!this->deserialize(obj.m18))return false; if(!this->deserialize(obj.m19))return false; if(!this->deserialize(obj.m20))return false; if(!this->deserialize(obj.m21))return false; if(!this->deserialize(obj.m22))return false;
#define XS_DESER_23(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false; if(!this->deserialize(obj.m13))return false; if(!this->deserialize(obj.m14))return false; if(!this->deserialize(obj.m15))return false; if(!this->deserialize(obj.m16))return false; if(!this->deserialize(obj.m17))return false; if(!this->deserialize(obj.m18))return false; if(!this->deserialize(obj.m19))return false; if(!this->deserialize(obj.m20))return false; if(!this->deserialize(obj.m21))return false; if(!this->deserialize(obj.m22))return false; if(!this->deserialize(obj.m23))return false;
#define XS_DESER_24(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23,m24) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false; if(!this->deserialize(obj.m13))return false; if(!this->deserialize(obj.m14))return false; if(!this->deserialize(obj.m15))return false; if(!this->deserialize(obj.m16))return false; if(!this->deserialize(obj.m17))return false; if(!this->deserialize(obj.m18))return false; if(!this->deserialize(obj.m19))return false; if(!this->deserialize(obj.m20))return false; if(!this->deserialize(obj.m21))return false; if(!this->deserialize(obj.m22))return false; if(!this->deserialize(obj.m23))return false; if(!this->deserialize(obj.m24))return false;
#define XS_DESER_25(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23,m24,m25) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false; if(!this->deserialize(obj.m13))return false; if(!this->deserialize(obj.m14))return false; if(!this->deserialize(obj.m15))return false; if(!this->deserialize(obj.m16))return false; if(!this->deserialize(obj.m17))return false; if(!this->deserialize(obj.m18))return false; if(!this->deserialize(obj.m19))return false; if(!this->deserialize(obj.m20))return false; if(!this->deserialize(obj.m21))return false; if(!this->deserialize(obj.m22))return false; if(!this->deserialize(obj.m23))return false; if(!this->deserialize(obj.m24))return false; if(!this->deserialize(obj.m25))return false;
#define XS_DESER_26(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23,m24,m25,m26) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false; if(!this->deserialize(obj.m13))return false; if(!this->deserialize(obj.m14))return false; if(!this->deserialize(obj.m15))return false; if(!this->deserialize(obj.m16))return false; if(!this->deserialize(obj.m17))return false; if(!this->deserialize(obj.m18))return false; if(!this->deserialize(obj.m19))return false; if(!this->deserialize(obj.m20))return false; if(!this->deserialize(obj.m21))return false; if(!this->deserialize(obj.m22))return false; if(!this->deserialize(obj.m23))return false; if(!this->deserialize(obj.m24))return false; if(!this->deserialize(obj.m25))return false; if(!this->deserialize(obj.m26))return false;
#define XS_DESER_27(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23,m24,m25,m26,m27) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false; if(!this->deserialize(obj.m13))return false; if(!this->deserialize(obj.m14))return false; if(!this->deserialize(obj.m15))return false; if(!this->deserialize(obj.m16))return false; if(!this->deserialize(obj.m17))return false; if(!this->deserialize(obj.m18))return false; if(!this->deserialize(obj.m19))return false; if(!this->deserialize(obj.m20))return false; if(!this->deserialize(obj.m21))return false; if(!this->deserialize(obj.m22))return false; if(!this->deserialize(obj.m23))return false; if(!this->deserialize(obj.m24))return false; if(!this->deserialize(obj.m25))return false; if(!this->deserialize(obj.m26))return false; if(!this->deserialize(obj.m27))return false;
#define XS_DESER_28(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23,m24,m25,m26,m27,m28) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false; if(!this->deserialize(obj.m13))return false; if(!this->deserialize(obj.m14))return false; if(!this->deserialize(obj.m15))return false; if(!this->deserialize(obj.m16))return false; if(!this->deserialize(obj.m17))return false; if(!this->deserialize(obj.m18))return false; if(!this->deserialize(obj.m19))return false; if(!this->deserialize(obj.m20))return false; if(!this->deserialize(obj.m21))return false; if(!this->deserialize(obj.m22))return false; if(!this->deserialize(obj.m23))return false; if(!this->deserialize(obj.m24))return false; if(!this->deserialize(obj.m25))return false; if(!this->deserialize(obj.m26))return false; if(!this->deserialize(obj.m27))return false; if(!this->deserialize(obj.m28))return false;
#define XS_DESER_29(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23,m24,m25,m26,m27,m28,m29) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false; if(!this->deserialize(obj.m13))return false; if(!this->deserialize(obj.m14))return false; if(!this->deserialize(obj.m15))return false; if(!this->deserialize(obj.m16))return false; if(!this->deserialize(obj.m17))return false; if(!this->deserialize(obj.m18))return false; if(!this->deserialize(obj.m19))return false; if(!this->deserialize(obj.m20))return false; if(!this->deserialize(obj.m21))return false; if(!this->deserialize(obj.m22))return false; if(!this->deserialize(obj.m23))return false; if(!this->deserialize(obj.m24))return false; if(!this->deserialize(obj.m25))return false; if(!this->deserialize(obj.m26))return false; if(!this->deserialize(obj.m27))return false; if(!this->deserialize(obj.m28))return false; if(!this->deserialize(obj.m29))return false;
#define XS_DESER_30(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23,m24,m25,m26,m27,m28,m29,m30) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false; if(!this->deserialize(obj.m13))return false; if(!this->deserialize(obj.m14))return false; if(!this->deserialize(obj.m15))return false; if(!this->deserialize(obj.m16))return false; if(!this->deserialize(obj.m17))return false; if(!this->deserialize(obj.m18))return false; if(!this->deserialize(obj.m19))return false; if(!this->deserialize(obj.m20))return false; if(!this->deserialize(obj.m21))return false; if(!this->deserialize(obj.m22))return false; if(!this->deserialize(obj.m23))return false; if(!this->deserialize(obj.m24))return false; if(!this->deserialize(obj.m25))return false; if(!this->deserialize(obj.m26))return false; if(!this->deserialize(obj.m27))return false; if(!this->deserialize(obj.m28))return false; if(!this->deserialize(obj.m29))return false; if(!this->deserialize(obj.m30))return false;
#define XS_DESER_31(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23,m24,m25,m26,m27,m28,m29,m30,m31) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false; if(!this->deserialize(obj.m13))return false; if(!this->deserialize(obj.m14))return false; if(!this->deserialize(obj.m15))return false; if(!this->deserialize(obj.m16))return false; if(!this->deserialize(obj.m17))return false; if(!this->deserialize(obj.m18))return false; if(!this->deserialize(obj.m19))return false; if(!this->deserialize(obj.m20))return false; if(!this->deserialize(obj.m21))return false; if(!this->deserialize(obj.m22))return false; if(!this->deserialize(obj.m23))return false; if(!this->deserialize(obj.m24))return false; if(!this->deserialize(obj.m25))return false; if(!this->deserialize(obj.m26))return false; if(!this->deserialize(obj.m27))return false; if(!this->deserialize(obj.m28))return false; if(!this->deserialize(obj.m29))return false; if(!this->deserialize(obj.m30))return false; if(!this->deserialize(obj.m31))return false;
#define XS_DESER_32(m1,m2,m3,m4,m5,m6,m7,m8,m9,m10,m11,m12,m13,m14,m15,m16,m17,m18,m19,m20,m21,m22,m23,m24,m25,m26,m27,m28,m29,m30,m31,m32) if(!this->deserialize(obj.m1))return false; if(!this->deserialize(obj.m2))return false; if(!this->deserialize(obj.m3))return false; if(!this->deserialize(obj.m4))return false; if(!this->deserialize(obj.m5))return false; if(!this->deserialize(obj.m6))return false; if(!this->deserialize(obj.m7))return false; if(!this->deserialize(obj.m8))return false; if(!this->deserialize(obj.m9))return false; if(!this->deserialize(obj.m10))return false; if(!this->deserialize(obj.m11))return false; if(!this->deserialize(obj.m12))return false; if(!this->deserialize(obj.m13))return false; if(!this->deserialize(obj.m14))return false; if(!this->deserialize(obj.m15))return false; if(!this->deserialize(obj.m16))return false; if(!this->deserialize(obj.m17))return false; if(!this->deserialize(obj.m18))return false; if(!this->deserialize(obj.m19))return false; if(!this->deserialize(obj.m20))return false; if(!this->deserialize(obj.m21))return false; if(!this->deserialize(obj.m22))return false; if(!this->deserialize(obj.m23))return false; if(!this->deserialize(obj.m24))return false; if(!this->deserialize(obj.m25))return false; if(!this->deserialize(obj.m26))return false; if(!this->deserialize(obj.m27))return false; if(!this->deserialize(obj.m28))return false; if(!this->deserialize(obj.m29))return false; if(!this->deserialize(obj.m30))return false; if(!this->deserialize(obj.m31))return false; if(!this->deserialize(obj.m32))return false;

//---------------------------------------------------------------------
// 鍏煎鏃х増 _SERIALIZE / _SERIALIZE2 / ... 瀹?(濮旀墭缁?XSER_OUT)
//---------------------------------------------------------------------
#define _SERIALIZE(Type, ...)       XSER_OUT(Type, __VA_ARGS__)
#define _SERIALIZE2(Type, ...)      XSER_OUT(Type, __VA_ARGS__)
#define _SERIALIZE3(Type, ...)      XSER_OUT(Type, __VA_ARGS__)
#define _SERIALIZE4(Type, ...)      XSER_OUT(Type, __VA_ARGS__)
#define _SERIALIZE5(Type, ...)      XSER_OUT(Type, __VA_ARGS__)
#define _SERIALIZE6(Type, ...)      XSER_OUT(Type, __VA_ARGS__)
#define _SERIALIZE7(Type, ...)      XSER_OUT(Type, __VA_ARGS__)
#define _SERIALIZE8(Type, ...)      XSER_OUT(Type, __VA_ARGS__)

#endif  // SERIALIZE_H