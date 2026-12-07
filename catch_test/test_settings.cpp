/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   注释行不保留（文档化限制），键值往返正常
 * @file    test_settings.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <string>

#include "yy/fs.h"
#include "yy/settings.h"

#define CATCH_CONFIG_MAIN
#include "catch.hpp"

using namespace yy;

TEST_CASE( "settings in memory get set" )
{
    IniSettings cfg;

    SECTION( "string int bool double" )
    {
        cfg.setString( "name", "meter" );
        cfg.setInt( "port", 502 );
        cfg.setBool( "enable", true );
        cfg.setDouble( "ratio", 0.25 );
        CHECK( cfg.getString( "name" ) == "meter" );
        CHECK( cfg.getInt( "port" ) == 502 );
        CHECK( cfg.getBool( "enable" ) == true );
        CHECK( cfg.getDouble( "ratio" ) == 0.25 );
    }

    SECTION( "section.key syntax" )
    {
        cfg.setString( "device.id", "SN001" );
        cfg.setInt( "device.baud", 9600 );
        cfg.setBool( "device.debug", false );
        CHECK( cfg.getString( "device.id" ) == "SN001" );
        CHECK( cfg.getInt( "device.baud" ) == 9600 );
        CHECK( cfg.getBool( "device.debug" ) == false );
        CHECK( cfg.contains( "device.baud" ) == true );
        CHECK( cfg.contains( "baud" ) == false );  // 默认节里没有
        CHECK( cfg.sections().size() == 1 );
        CHECK( cfg.sections()[ 0 ] == "device" );
    }

    SECTION( "missing keys return defaults" )
    {
        CHECK( cfg.getString( "no.key", "dft" ) == "dft" );
        CHECK( cfg.getInt( "no.key", -7 ) == -7 );
        CHECK( cfg.getBool( "no.key", true ) == true );
        CHECK( cfg.getDouble( "no.key", 1.5 ) == 1.5 );
        CHECK( cfg.contains( "no.key" ) == false );
    }

    SECTION( "unparsable values return defaults" )
    {
        cfg.setString( "a", "abc" );
        cfg.setString( "b", "12abc" );
        cfg.setString( "c", "" );
        CHECK( cfg.getInt( "a", 9 ) == 9 );
        CHECK( cfg.getInt( "b", 9 ) == 9 );  // 尾随字符拒绝
        CHECK( cfg.getInt( "c", 9 ) == 9 );
        CHECK( cfg.getDouble( "a", 2.5 ) == 2.5 );
        CHECK( cfg.getBool( "a", true ) == true );  // 非法布尔 → 默认
    }

    SECTION( "bool text variants" )
    {
        cfg.setString( "t1", "TRUE" );
        cfg.setString( "t2", "yes" );
        cfg.setString( "t3", "1" );
        cfg.setString( "f1", "Off" );
        cfg.setString( "f2", "0" );
        CHECK( cfg.getBool( "t1" ) == true );
        CHECK( cfg.getBool( "t2" ) == true );
        CHECK( cfg.getBool( "t3" ) == true );
        CHECK( cfg.getBool( "f1" ) == false );
        CHECK( cfg.getBool( "f2" ) == false );
    }

    SECTION( "remove_key and clear" )
    {
        cfg.setString( "device.id", "SN001" );
        cfg.setString( "device.baud", "9600" );
        cfg.setString( "name", "root" );
        CHECK( cfg.remove_key( "device.baud" ) == true );
        CHECK( cfg.contains( "device.id" ) == true );
        CHECK( cfg.remove_key( "device.baud" ) == false );  // 已不存在
        CHECK( cfg.remove_key( "no.key" ) == false );
        cfg.remove_key( "device.id" );
        CHECK( cfg.sections().empty() == true );  // 空节被移除
        cfg.clear();
        CHECK( cfg.contains( "name" ) == false );
    }

    SECTION( "invalid keys ignored" )
    {
        cfg.setString( "", "v" );      // 空键
        cfg.setString( "sec.", "v" );  // 键名为空
        CHECK( cfg.contains( "" ) == false );
        CHECK( cfg.contains( "sec." ) == false );
    }
}

TEST_CASE( "settings save load roundtrip" )
{
    fs::TempDir td( ".", "yy_test_settings_" );
    REQUIRE( td.ok() );
    const std::string path = fs::pathJoin( td.path(), "app.ini" );

    SECTION( "full roundtrip" )
    {
        IniSettings cfg( path );
        cfg.setString( "name", "meter-01" );
        cfg.setInt( "port", 502 );
        cfg.setBool( "enable", true );
        cfg.setDouble( "ratio", 0.5 );
        cfg.setString( "device.id", "SN2026" );
        cfg.setInt( "device.baud", 9600 );
        REQUIRE( cfg.save() == true );
        CHECK( fs::isFile( path ) == true );

        IniSettings cfg2;
        CHECK( cfg2.load( path ) == true );
        CHECK( cfg2.getString( "name" ) == "meter-01" );
        CHECK( cfg2.getInt( "port" ) == 502 );
        CHECK( cfg2.getBool( "enable" ) == true );
        CHECK( cfg2.getDouble( "ratio" ) == 0.5 );
        CHECK( cfg2.getString( "device.id" ) == "SN2026" );
        CHECK( cfg2.getInt( "device.baud" ) == 9600 );
        CHECK( cfg2.contains( "name" ) == true );
        CHECK( cfg2.contains( "device.id" ) == true );

        const StringList secs = cfg2.sections();
        REQUIRE( secs.size() == 1 );
        CHECK( secs[ 0 ] == "device" );
    }

    SECTION( "save creates missing directories" )
    {
        const std::string deep =
            fs::pathJoin( td.path(), "conf", "sub", "dev.ini" );
        IniSettings cfg( deep );
        cfg.setString( "addr", "192.168.1.10" );
        CHECK( cfg.save() == true );
        CHECK( fs::isFile( deep ) == true );
        CHECK( IniSettings( deep ).getString( "addr" ) == "192.168.1.10" );
    }

    SECTION( "load missing file keeps path for later save" )
    {
        const std::string p2 = fs::pathJoin( td.path(), "new.ini" );
        CHECK( fs::exists( p2 ) == false );
        IniSettings cfg( p2 );  // 文件不存在 → 空配置
        CHECK( cfg.getString( "k", "dft" ) == "dft" );
        cfg.setInt( "k", 123 );
        CHECK( cfg.save() == true );  // path 已记录，可直接保存
        CHECK( IniSettings( p2 ).getInt( "k" ) == 123 );
    }

    SECTION( "double precision roundtrip" )
    {
        IniSettings cfg( path );
        const double v = 3.141592653589793;
        cfg.setDouble( "pi", v );
        REQUIRE( cfg.save() == true );
        CHECK( IniSettings( path ).getDouble( "pi" ) == v );  // %.17g 精确往返
    }
}

TEST_CASE( "settings parse ini text" )
{
    fs::TempDir td( ".", "yy_test_settings_parse_" );
    REQUIRE( td.ok() );

    SECTION( "comments sections and trim" )
    {
        const std::string path = fs::pathJoin( td.path(), "raw.ini" );
        {
            fs::file f( path, 'w' );
            f.write( "; top comment\n"
                     "# another comment\n"
                     "\n"
                     "root = bare\n"
                     "[server]\n"
                     "host = 10.0.0.1\n"
                     "port=8080\n"
                     "  spaced  =  value  \n"
                     "[client]\n"
                     "timeout=5\n" );
        }
        IniSettings cfg;
        CHECK( cfg.load( path ) == true );
        CHECK( cfg.getString( "root" ) == "bare" );
        CHECK( cfg.getString( "server.host" ) == "10.0.0.1" );
        CHECK( cfg.getInt( "server.port" ) == 8080 );
        CHECK( cfg.getString( "server.spaced" ) == "value" );  // 值已 trim
        CHECK( cfg.getInt( "client.timeout" ) == 5 );
        const StringList secs = cfg.sections();
        REQUIRE( secs.size() == 2 );
        CHECK( secs[ 0 ] == "client" );
        CHECK( secs[ 1 ] == "server" );
    }

    SECTION( "comments are lost after save (documented)" )
    {
        const std::string path = fs::pathJoin( td.path(), "cmt.ini" );
        {
            fs::file f( path, 'w' );
            f.write( "; comment line\n# hash comment\nk=v\n" );
        }
        IniSettings cfg( path );
        CHECK( cfg.getString( "k" ) == "v" );
        REQUIRE( cfg.save() == true );
        // 注释行不保留（文档化限制），键值往返正常
        const std::string saved = fs::file( path, 'r' ).readAll();
        CHECK( saved.find( "comment" ) == std::string::npos );
        CHECK( IniSettings( path ).getString( "k" ) == "v" );
    }

    SECTION( "value keeps colon and equals" )
    {
        const std::string path = fs::pathJoin( td.path(), "val.ini" );
        {
            fs::file f( path, 'w' );
            f.write( "url=http://a.b?x=1\n" );
        }
        IniSettings cfg( path );
        // 按第一个 '=' 分割，其余 '=' 属于值
        CHECK( cfg.getString( "url" ) == "http://a.b?x=1" );
    }

    SECTION( "load failure on bad path" )
    {
        IniSettings cfg;
        CHECK( cfg.load( fs::pathJoin( td.path(), "not_exist.ini" ) )
               == false );
        CHECK( cfg.getString( "k", "dft" ) == "dft" );
        // path 已记录，load 失败后仍可首次 save 建文件（设计行为）
        CHECK( cfg.save() == true );
        CHECK( fs::isFile( fs::pathJoin( td.path(), "not_exist.ini" ) )
               == true );
    }
}
