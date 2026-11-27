#include <iostream>
#include <string>

#include "yy/fs.h"
#include "yy/lock_file.h"
#include "yy/save_file.h"
#include "yy/settings.h"

using namespace yy;

int main()
{
    std::cout << "=== Persistence Utilities Demo ===" << std::endl;

    // RAII 临时目录隔离演示区
    fs::TempDir work(".", "yy_demo_cfg_");
    if (!work.ok())
    {
        std::cout << "create temp dir failed" << std::endl;
        return 1;
    }
    const std::string& root = work.path();

    // 测试1: IniSettings 写入与读取（含 section.key 语法）
    std::cout << "\n[Test 1] IniSettings set & get" << std::endl;
    {
        const std::string path = fs::path_join(root, "app.ini");
        IniSettings cfg(path);
        cfg.set_string("name", "meter-01");
        cfg.set_int("port", 502);
        cfg.set_bool("enable", true);
        cfg.set_double("ratio", 0.5);
        cfg.set_string("device.id", "SN20261126");
        cfg.set_int("device.baud", 9600);
        std::cout << "  save: " << cfg.save() << " -> " << path << std::endl;
        std::cout << "  sections: " << cfg.sections().size() << std::endl;

        // 重新加载验证往返一致
        IniSettings cfg2(path);
        std::cout << "  name: " << cfg2.get_string("name") << std::endl;
        std::cout << "  port: " << cfg2.get_int("port") << std::endl;
        std::cout << "  enable: " << cfg2.get_bool("enable") << std::endl;
        std::cout << "  ratio: " << cfg2.get_double("ratio") << std::endl;
        std::cout << "  device.id: " << cfg2.get_string("device.id") << std::endl;
        std::cout << "  device.baud: " << cfg2.get_int("device.baud") << std::endl;
        std::cout << "  missing -> default: '" << cfg2.get_string("no.key", "dft")
                  << "', int: " << cfg2.get_int("no.key", -1) << std::endl;
    }

    // 测试2: IniSettings 自动建目录 + remove_key / contains
    std::cout << "\n[Test 2] IniSettings mkdir_p / remove / contains" << std::endl;
    {
        const std::string path = fs::path_join(root, "conf", "sub", "dev.ini");
        IniSettings cfg(path);
        cfg.set_string("addr", "192.168.1.10");
        std::cout << "  save to deep dir: " << cfg.save() << std::endl;
        std::cout << "  contains addr: " << cfg.contains("addr") << std::endl;
        cfg.remove_key("addr");
        std::cout << "  after remove contains(0): " << cfg.contains("addr")
                  << std::endl;
    }

    // 测试3: SaveFile 原子事务写入
    std::cout << "\n[Test 3] SaveFile atomic write" << std::endl;
    {
        const std::string target = fs::path_join(root, "data.bin");

        // 正常提交：写入成功
        SaveFile sf;
        sf.open(target);
        sf.write("v1-content");
        std::cout << "  commit v1: " << sf.commit() << std::endl;
        std::cout << "  content: '" << fs::file(target, 'r').read_all()
                  << "'" << std::endl;

        // 覆盖写入 v2：rename 原子替换
        SaveFile sf2;
        sf2.open(target);
        sf2.write("v2-content-updated");
        std::cout << "  commit v2: " << sf2.commit() << std::endl;
        std::cout << "  content: '" << fs::file(target, 'r').read_all()
                  << "'" << std::endl;

        // 不 commit 直接析构：目标文件保持 v2 原样
        {
            SaveFile sf3;
            sf3.open(target);
            sf3.write("broken-content");
        }  // sf3 析构自动 cancel
        std::cout << "  no-commit destroy, content still: '"
                  << fs::file(target, 'r').read_all() << "'" << std::endl;
    }

    // 测试4: LockFile 防重复启动
    std::cout << "\n[Test 4] LockFile" << std::endl;
    {
        const std::string lock_path = fs::path_join(root, "app.lock");

        LockFile lock1(lock_path);
        std::cout << "  first try_lock: " << lock1.try_lock() << std::endl;

        LockFile lock2(lock_path);
        std::cout << "  second try_lock (should be 0): " << lock2.try_lock()
                  << std::endl;

        lock1.unlock();
        std::cout << "  after unlock, third try_lock: " << lock2.try_lock()
                  << std::endl;
        lock2.unlock();

        // 陈旧锁抢占：伪造一个已退出进程（pid 不存在）持有的锁
        {
            fs::file f(lock_path, 'w');
            f.write("999999999 1000000000\n");
        }
        LockFile lock3(lock_path);
        std::cout << "  steal stale lock (dead pid): " << lock3.try_lock()
                  << std::endl;
        lock3.unlock();
    }

    std::cout << "\n=== Persistence demo completed! ===" << std::endl;
    return 0;
}
