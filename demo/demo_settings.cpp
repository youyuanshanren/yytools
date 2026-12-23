/************************************************************************
 * @copyright Copyright (c) 2026
 *            All rights reserved.
 * **********************************************************************
 * @brief   RAII 临时目录隔离演示区
 * @file    demo_settings.cpp
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2026-12-07
 * **********************************************************************
 * @remarks
 ************************************************************************/

#include <iostream>
#include <string>

#include "yy/YFs.h"
#include "yy/YLibraryGuard.h"
#include "yy/YLockFile.h"
#include "yy/YSaveFile.h"
#include "yy/YSettings.h"

using namespace yy;

int main()
{
    yy::LibraryGuard guard;  // 库生命周期：构造初始化 / 析构按序释放
    std::cout << "=== Persistence Utilities Demo ===" << std::endl;

    // RAII 临时目录隔离演示区
    yy::YTempDir work( ".", "yy_demo_cfg_" );
    if ( !work.ok() )
    {
        std::cout << "create temp dir failed" << std::endl;
        return 1;
    }
    const std::string& root = work.path();

    // 测试1: YIniSettings 写入与读取（含 section.key 语法）
    std::cout << "\n[Test 1] YIniSettings set & get" << std::endl;
    {
        const std::string path = yy::pathJoin( root, "app.ini" );
        YIniSettings cfg( path );
        cfg.setString( "name", "meter-01" );
        cfg.setInt( "port", 502 );
        cfg.setBool( "enable", true );
        cfg.setDouble( "ratio", 0.5 );
        cfg.setString( "device.id", "SN20261126" );
        cfg.setInt( "device.baud", 9600 );
        std::cout << "  save: " << cfg.save() << " -> " << path << std::endl;
        std::cout << "  sections: " << cfg.sections().size() << std::endl;

        // 重新加载验证往返一致
        YIniSettings cfg2( path );
        std::cout << "  name: " << cfg2.getString( "name" ) << std::endl;
        std::cout << "  port: " << cfg2.getInt( "port" ) << std::endl;
        std::cout << "  enable: " << cfg2.getBool( "enable" ) << std::endl;
        std::cout << "  ratio: " << cfg2.getDouble( "ratio" ) << std::endl;
        std::cout << "  device.id: " << cfg2.getString( "device.id" )
                  << std::endl;
        std::cout << "  device.baud: " << cfg2.getInt( "device.baud" )
                  << std::endl;
        std::cout << "  missing -> default: '"
                  << cfg2.getString( "no.key", "dft" )
                  << "', int: " << cfg2.getInt( "no.key", -1 ) << std::endl;
    }

    // 测试2: YIniSettings 自动建目录 + remove_key / contains
    std::cout << "\n[Test 2] YIniSettings makeDirs / remove / contains"
              << std::endl;
    {
        const std::string path = yy::pathJoin( root, "conf", "sub", "dev.ini" );
        YIniSettings cfg( path );
        cfg.setString( "addr", "192.168.1.10" );
        std::cout << "  save to deep dir: " << cfg.save() << std::endl;
        std::cout << "  contains addr: " << cfg.contains( "addr" ) << std::endl;
        cfg.remove_key( "addr" );
        std::cout << "  after remove YString::contains(0): " << cfg.contains( "addr" )
                  << std::endl;
    }

    // 测试3: YSaveFile 原子事务写入
    std::cout << "\n[Test 3] YSaveFile atomic write" << std::endl;
    {
        const std::string target = yy::pathJoin( root, "data.bin" );

        // 正常提交：写入成功
        YSaveFile sf;
        sf.open( target );
        sf.write( "v1-content" );
        std::cout << "  commit v1: " << sf.commit() << std::endl;
        std::cout << "  content: '" << YFile( target, 'r' ).readAll() << "'"
                  << std::endl;

        // 覆盖写入 v2：rename 原子替换
        YSaveFile sf2;
        sf2.open( target );
        sf2.write( "v2-content-updated" );
        std::cout << "  commit v2: " << sf2.commit() << std::endl;
        std::cout << "  content: '" << YFile( target, 'r' ).readAll() << "'"
                  << std::endl;

        // 不 commit 直接析构：目标文件保持 v2 原样
        {
            YSaveFile sf3;
            sf3.open( target );
            sf3.write( "broken-content" );
        }  // sf3 析构自动 cancel
        std::cout << "  no-commit destroy, content still: '"
                  << YFile( target, 'r' ).readAll() << "'" << std::endl;
    }

    // 测试4: YLockFile 防重复启动
    std::cout << "\n[Test 4] YLockFile" << std::endl;
    {
        const std::string lock_path = yy::pathJoin( root, "app.lock" );

        YLockFile lock1( lock_path );
        std::cout << "  first tryLock: " << lock1.tryLock() << std::endl;

        YLockFile lock2( lock_path );
        std::cout << "  second tryLock (should be 0): " << lock2.tryLock()
                  << std::endl;

        lock1.unlock();
        std::cout << "  after unlock, third tryLock: " << lock2.tryLock()
                  << std::endl;
        lock2.unlock();

        // 陈旧锁抢占：伪造一个已退出进程（pid 不存在）持有的锁
        {
            YFile f( lock_path, 'w' );
            f.write( "999999999 1000000000\n" );
        }
        YLockFile lock3( lock_path );
        std::cout << "  steal stale lock (dead pid): " << lock3.tryLock()
                  << std::endl;
        lock3.unlock();
    }

    std::cout << "\n=== Persistence demo completed! ===" << std::endl;
    return 0;
}
