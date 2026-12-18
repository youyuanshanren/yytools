/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   yy::DataStream 使用演示（类 QDataStream 风格）
 * @file    demo_data_stream.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-11
 * **********************************************************************
 * @remarks
 * 演示内容：
 *   1. 连续写入多个对象到同一条流（QDataStream 的核心用法）；
 *   2. 全部 STL 容器往返（vector/list/deque/set/map/unordered/array/
 *      pair/tuple/optional/variant，含嵌套组合）；
 *   3. 字节序（大端/小端）与版本头；
 *   4. 错误路径：数据不足时返回 false 而不是崩溃；
 *   5. 自定义结构体：YY_PACK_REFLECT 声明成员后 write/read 自动支持。
 ************************************************************************/
#include <cstdio>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <variant>
#include <vector>

#include "yy/yypack_data_stream.h"
#include "yy/yypack_reflect.h"

// 自定义结构体：类外声明成员反射后，DataStream::write / read 自动支持
struct DemoPoint
{
    int32_t x;
    int32_t y;
};
YY_PACK_REFLECT( DemoPoint, x, y )

struct DemoCameraCfg
{
    int32_t     id;
    DemoPoint   offset;     // 嵌套反射结构体
    float       gains[ 2 ]; // C 数组成员
    std::string name;
};
YY_PACK_REFLECT( DemoCameraCfg, id, offset, gains, name )

int yyDemoDataStreamMain();

int main()
{
    return yyDemoDataStreamMain();
}

/************************************************************************
 * @brief   数据流演示主体
 * @return  int 0 表示全部通过
 ************************************************************************/
int yyDemoDataStreamMain()
{
    std::printf( "=== DataStream Demo ===\n" );

    bool ok = true;

    // -----------------------------------------------------------------
    // 1. 连续写入多个对象
    // -----------------------------------------------------------------
    {
        yy::DataStream ds;
        ds.writeHeader();

        const std::string name = "yytools";
        const int32_t     id   = 20261211;
        const double      score = 99.5;
        const bool        alive = true;

        ds << name << id << score << alive;

        yy::DataStream in( ds.data() );
        if ( !in.readHeader() )
        {
            std::printf( "[FAIL] 流头读取失败\n" );
            ok = false;
        }
        else
        {
            std::string rname;
            int32_t     rid     = 0;
            double      rscore  = 0;
            bool        ralive  = false;
            in >> rname >> rid >> rscore >> ralive;

            if ( rname != name || rid != id || rscore != score || ralive != alive )
            {
                std::printf( "[FAIL] 连续读写往返不一致\n" );
                ok = false;
            }
            else
            {
                std::printf( "[PASS] 连续流式读写正常：%s / %d / %.1f / %d\n",
                             rname.c_str(), rid, rscore, ralive ? 1 : 0 );
            }
        }
    }

    // -----------------------------------------------------------------
    // 2. STL 容器往返
    // -----------------------------------------------------------------
    {
        std::vector<int>                       vec  { 1, 2, 3, 4, 5 };
        std::list<std::string>                 lst  { "a", "b" };
        std::deque<double>                     dq   { 1.5, 2.5 };
        std::set<int>                          st   { 3, 1, 2 };
        std::map<std::string, int>             mp   { { "x", 1 }, { "y", 2 } };
        std::unordered_map<int, std::string>   ump  { { 7, "seven" } };
        std::pair<int, std::string>            pr   { 42, "answer" };
        std::tuple<int, double, std::string>   tp   { 1, 2.0, "three" };
        std::optional<int>                     opt  { 99 };
        std::variant<int, std::string>         var  = std::string( "variant" );
        std::vector<bool>                      vbool{ true, false, true };
        std::vector<std::map<std::string, std::vector<int>>> nested {
            { { "a", { 1, 2 } } },
            { { "b", { 3 } } } };

        yy::DataStream ds;
        ds << vec << lst << dq << st << mp << ump << pr << tp << opt << var
           << vbool << nested;

        yy::DataStream in( ds.data() );
        std::vector<int>                       rvec;
        std::list<std::string>                 rlst;
        std::deque<double>                     rdq;
        std::set<int>                          rst;
        std::map<std::string, int>             rmp;
        std::unordered_map<int, std::string>   rump;
        std::pair<int, std::string>            rpr;
        std::tuple<int, double, std::string>   rtp;
        std::optional<int>                     ropt;
        std::variant<int, std::string>         rvar;
        std::vector<bool>                      rvbool;
        std::vector<std::map<std::string, std::vector<int>>> rnested;

        in >> rvec >> rlst >> rdq >> rst >> rmp >> rump >> rpr >> rtp >> ropt
           >> rvar >> rvbool >> rnested;

        const bool allOk = rvec == vec && rlst == lst && rdq == dq && rst == st
                        && rmp == mp && rump == ump && rpr == pr && rtp == tp
                        && ropt == opt && rvar == var && rvbool == vbool
                        && rnested == nested;
        if ( !allOk )
        {
            std::printf( "[FAIL] STL 容器往返不一致\n" );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] 全部 STL 容器往返一致（含嵌套与 vector<bool>）\n" );
        }
    }

    // -----------------------------------------------------------------
    // 3. 字节序
    // -----------------------------------------------------------------
    {
        yy::DataStream be;
        be.setByteOrder( yy::ByteOrder::BigEndian );
        be.writeUInt32( 0x01020304 );

        yy::DataStream le;
        le.setByteOrder( yy::ByteOrder::LittleEndian );
        le.writeUInt32( 0x01020304 );

        if ( be.data() == le.data() )
        {
            std::printf( "[FAIL] 大端/小端编码结果相同，字节序未生效\n" );
            ok = false;
        }
        else
        {
            yy::DataStream in( le.data() );
            in.setByteOrder( yy::ByteOrder::LittleEndian );
            uint32_t v = 0;
            in.readUInt32( v );
            if ( v != 0x01020304 )
            {
                std::printf( "[FAIL] 小端解码错误：0x%08X\n", v );
                ok = false;
            }
            else
            {
                std::printf( "[PASS] 字节序生效：大端=%02X%02X%02X%02X 小端=%02X%02X%02X%02X\n",
                             be.data()[ 0 ], be.data()[ 1 ], be.data()[ 2 ], be.data()[ 3 ],
                             le.data()[ 0 ], le.data()[ 1 ], le.data()[ 2 ], le.data()[ 3 ] );
            }
        }
    }

    // -----------------------------------------------------------------
    // 4. 错误路径：数据不足
    // -----------------------------------------------------------------
    {
        yy::DataStream ds;
        ds.writeUInt32( 1234 );

        yy::DataStream in( ds.data() );
        std::string s;
        // 流里只有 4 字节，字符串长度前缀会被读成 1234 → 超出剩余字节 → 失败
        const bool ret = in.readString( s );
        if ( ret || in.ok() )
        {
            std::printf( "[FAIL] 截断数据未被检出（ret=%d）\n", ret ? 1 : 0 );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] 截断数据被正确拒绝：%s\n",
                         in.errorString().c_str() );
        }
    }

    // -----------------------------------------------------------------
    // 5. 自定义结构体：YY_PACK_REFLECT 声明成员后自动序列化
    // -----------------------------------------------------------------
    {
        DemoCameraCfg cfg;
        cfg.id     = 7;
        cfg.offset = { 3, 4 };
        cfg.gains[ 0 ] = 1.5F;
        cfg.gains[ 1 ] = 2.5F;
        cfg.name   = "cam0";

        yy::DataStream ds;
        const bool wr = ds.write( cfg );

        DemoCameraCfg back;
        yy::DataStream in( ds.data() );
        const bool rd = in.read( back );

        const bool same = wr && rd && back.id == 7 && back.offset.x == 3
                          && back.offset.y == 4 && back.gains[ 0 ] == 1.5F
                          && back.gains[ 1 ] == 2.5F && back.name == "cam0";
        if ( !same )
        {
            std::printf( "[FAIL] 自定义结构体反射序列化往返失败\n" );
            ok = false;
        }
        else
        {
            std::printf( "[PASS] 自定义结构体（嵌套 + C 数组 + string）反射往返，%u 字节\n",
                         static_cast<unsigned>( ds.size() ) );
        }
    }

    std::printf( "=== DataStream Demo %s ===\n", ok ? "全部通过" : "存在失败项" );
    return ok ? 0 : 1;
}
