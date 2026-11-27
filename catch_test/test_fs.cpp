#include <algorithm>
#include <string>
#include <vector>

#include "yy/datatime.h"
#include "yy/fs.h"
#include "yy/os.h"

#define CATCH_CONFIG_MAIN
#include "catch.hpp"

using namespace yy;

TEST_CASE("fs path tools")
{
    SECTION("path_join")
    {
        CHECK(fs::path_join("a", "b") == "a/b");
        CHECK(fs::path_join("/x/", "y") == "/x/y");
        CHECK(fs::path_join("", "a") == "a");
        CHECK(fs::path_join("a") == "a");
        CHECK(fs::path_join(std::string("/tmp"), "sub", "f.txt")
              == "/tmp/sub/f.txt");
    }

    SECTION("norm")
    {
        CHECK(fs::norm("") == ".");
        CHECK(fs::norm(".") == ".");
        CHECK(fs::norm("/") == "/");
        CHECK(fs::norm("a/./b") == "a/b");
        CHECK(fs::norm("a/b/../c") == "a/c");
        CHECK(fs::norm("a/b/..") == "a");
        CHECK(fs::norm("a/../../b") == "../b");
        CHECK(fs::norm("/a/..") == "/");
        CHECK(fs::norm("/../a") == "/a");
        CHECK(fs::norm("a//b") == "a/b");
    }

    SECTION("basename")
    {
        CHECK(fs::basename("/a/b.txt") == "b.txt");
        CHECK(fs::basename("a/") == "a");
        CHECK(fs::basename("/") == "/");
        CHECK(fs::basename("plain") == "plain");
        CHECK(fs::basename(fs::path_join("/data", "log", "app.log")) == "app.log");
    }

    SECTION("dirname")
    {
        CHECK(fs::dirname("/a/b.txt") == "/a");
        CHECK(fs::dirname("b.txt") == ".");
        CHECK(fs::dirname("/") == "/");
        CHECK(fs::dirname("/a/") == "/");
        CHECK(fs::dirname("dir/f") == "dir");
    }

    SECTION("extname")
    {
        CHECK(fs::extname("a.txt") == "txt");
        CHECK(fs::extname("a.tar.gz") == "gz");
        CHECK(fs::extname(".gitignore") == "");
        CHECK(fs::extname("noext") == "");
        CHECK(fs::extname("/d/a.TXT") == "TXT");  // 不做大小写转换
    }
}

TEST_CASE("fs file five modes")
{
    fs::TempDir td(".", "yy_test_fs_file_");
    REQUIRE(td.ok());
    const std::string p = fs::path_join(td.path(), "f.txt");

    SECTION("w create and r read_all")
    {
        fs::file fw;
        CHECK(fw.open(p, 'w') == true);
        CHECK(fw.write("hello") == 5);
        CHECK(fw.write(std::string(" world")) == 6);
        fw.close();
        CHECK(static_cast<bool>(fw) == false);

        fs::file fr;
        REQUIRE(fr.open(p, 'r') == true);
        CHECK(fr.read_all() == "hello world");
        CHECK(fr.size() == 11);
    }

    SECTION("a append")
    {
        fs::file(p, 'w').write("line1\n");
        {
            fs::file fa;
            REQUIRE(fa.open(p, 'a') == true);
            fa.write("line2\n");
        }
        CHECK(fs::file(p, 'r').read_all() == "line1\nline2\n");
    }

    SECTION("m modify without create")
    {
        fs::file(p, 'w').write("abcdef");
        {
            fs::file fm;
            REQUIRE(fm.open(p, 'm') == true);  // 保留内容
            fm.seek(2, 'b');
            fm.write("XY");
        }
        CHECK(fs::file(p, 'r').read_all() == "abXYef");

        fs::file fm2;
        CHECK(fm2.open(fs::path_join(td.path(), "missing.bin"), 'm') == false);
        CHECK(fs::exists(fs::path_join(td.path(), "missing.bin")) == false);
    }

    SECTION("+ read write truncate create")
    {
        fs::file(p, 'w').write("old-content");
        {
            fs::file fp;
            REQUIRE(fp.open(p, '+') == true);  // 截断重建
            fp.write("new");
            fp.seek(0, 'b');
            char buf[16] = {0};
            CHECK(fp.read(buf, sizeof(buf) - 1) == 3);
            CHECK(std::string(buf) == "new");
        }
        CHECK(fs::file(p, 'r').read_all() == "new");
    }

    SECTION("seek from end")
    {
        fs::file fw;
        REQUIRE(fw.open(p, '+') == true);  // 'w' 是只写流，写后读需 '+' 模式
        fw.write("0123456789");
        CHECK(fw.size() == 10);
        CHECK(fw.seek(-4, 'e') == true);
        char buf[8] = {0};
        CHECK(fw.read(buf, 4) == 4);
        CHECK(std::string(buf) == "6789");
    }

    SECTION("invalid mode and empty path")
    {
        fs::file f;
        CHECK(f.open(p, 'x') == false);
        CHECK(f.open("", 'w') == false);
        CHECK(f.read_all().empty());
        CHECK(f.write("x") == 0);
    }
}

TEST_CASE("fs dir iteration")
{
    fs::TempDir td(".", "yy_test_fs_dir_");
    REQUIRE(td.ok());

    const std::string sub = fs::path_join(td.path(), "sub");
    REQUIRE(fs::mkdir(sub) == true);
    fs::file(fs::path_join(sub, "a.txt"), 'w').write("a");
    fs::file(fs::path_join(sub, "b.log"), 'w').write("b");
    REQUIRE(fs::mkdir(fs::path_join(sub, "inner")) == true);

    fs::dir d;
    REQUIRE(d.open(sub) == true);

    std::vector<std::string> names;
    size_t dir_count = 0;
    for (const auto& e : d)
    {
        names.push_back(e.name);
        if (e.is_dir)
        {
            ++dir_count;
        }
    }
    // 跳过 "." ".."，两个文件 + 一个子目录
    REQUIRE(names.size() == 3);
    CHECK(dir_count == 1);
    CHECK(std::find(names.begin(), names.end(), ".") == names.end());
    CHECK(std::find(names.begin(), names.end(), "..") == names.end());

    // 重新 begin 可再次遍历
    size_t again = 0;
    for (auto it = d.begin(); it != d.end(); ++it)
    {
        ++again;
    }
    CHECK(again == 3);

    // 迭代器解引用操作符
    auto it = d.begin();
    CHECK(it->name.empty() == false);
    CHECK((++it) != d.end());

    fs::dir bad;
    CHECK(bad.open(fs::path_join(sub, "a.txt")) == false);  // 是文件不是目录
}

TEST_CASE("fs stat functions")
{
    fs::TempDir td(".", "yy_test_fs_stat_");
    REQUIRE(td.ok());

    const std::string f = fs::path_join(td.path(), "x.bin");
    const std::string d = fs::path_join(td.path(), "d");
    REQUIRE(fs::mkdir(d) == true);
    {
        fs::file fw;
        REQUIRE(fw.open(f, 'w') == true);
        fw.write(std::string(128, 'z'));
    }

    CHECK(fs::exists(f) == true);
    CHECK(fs::is_file(f) == true);
    CHECK(fs::is_dir(f) == false);
    CHECK(fs::is_dir(d) == true);
    CHECK(fs::is_file(d) == false);
    CHECK(fs::fsize(f) == 128);
    CHECK(fs::mtime(f) > 0);

    const fs::StatInfo info = fs::get_info(f);
    CHECK(info.exist == true);
    CHECK(info.is_file == true);
    CHECK(info.is_dir == false);
    CHECK(info.size == 128);
    CHECK(info.mtime_sec == fs::mtime(f));

    const std::string missing = fs::path_join(td.path(), "none.xyz");
    CHECK(fs::exists(missing) == false);
    CHECK(fs::is_file(missing) == false);
    CHECK(fs::fsize(missing) == -1);
    CHECK(fs::mtime(missing) == 0);
    const fs::StatInfo mi = fs::get_info(missing);
    CHECK(mi.exist == false);
    CHECK(mi.size == 0);
}

TEST_CASE("fs mkdir rmdir remove_file")
{
    fs::TempDir td(".", "yy_test_fs_mkdir_");
    REQUIRE(td.ok());

    const std::string d = fs::path_join(td.path(), "d1");
    CHECK(fs::mkdir(d) == true);
    CHECK(fs::mkdir(d) == true);  // 已存在视为成功
    CHECK(fs::is_dir(d) == true);

    CHECK(fs::rmdir(d) == true);
    CHECK(fs::exists(d) == false);

    // 非空目录 rmdir 失败
    const std::string d2 = fs::path_join(td.path(), "d2");
    fs::mkdir(d2);
    fs::file(fs::path_join(d2, "x"), 'w').write("x");
    CHECK(fs::rmdir(d2) == false);

    CHECK(fs::remove_file(fs::path_join(d2, "x")) == true);
    CHECK(fs::exists(fs::path_join(d2, "x")) == false);
}

TEST_CASE("fs mkdir_p and rm_r")
{
    fs::TempDir td(".", "yy_test_fs_tree_");
    REQUIRE(td.ok());

    const std::string deep = fs::path_join(td.path(), "l1", "l2", "l3");
    CHECK(fs::mkdir_p(deep) == true);
    CHECK(fs::is_dir(deep) == true);
    CHECK(fs::mkdir_p(deep) == true);  // 幂等

    // 嵌套文件与目录
    fs::file(fs::path_join(deep, "f1"), 'w').write("1");
    const std::string sub = fs::path_join(td.path(), "l1", "l2", "other");
    CHECK(fs::mkdir_p(sub) == true);
    fs::file(fs::path_join(sub, "f2"), 'w').write("2");

    CHECK(fs::rm_r(fs::path_join(td.path(), "l1")) == true);
    CHECK(fs::exists(fs::path_join(td.path(), "l1")) == false);
    CHECK(fs::rm_r(fs::path_join(td.path(), "nothing")) == false);
}

TEST_CASE("fs mv and copy_file")
{
    fs::TempDir td(".", "yy_test_fs_mv_");
    REQUIRE(td.ok());

    SECTION("mv file rename and overwrite")
    {
        const std::string a = fs::path_join(td.path(), "a.txt");
        const std::string b = fs::path_join(td.path(), "b.txt");
        fs::file(a, 'w').write("AAA");
        fs::file(b, 'w').write("BBB");

        CHECK(fs::mv(a, b) == true);  // rename 覆盖已有目标
        CHECK(fs::exists(a) == false);
        CHECK(fs::file(b, 'r').read_all() == "AAA");
    }

    SECTION("mv dir")
    {
        const std::string d1 = fs::path_join(td.path(), "d1");
        const std::string d2 = fs::path_join(td.path(), "d2");
        REQUIRE(fs::mkdir_p(fs::path_join(d1, "inner")) == true);
        fs::file(fs::path_join(d1, "inner", "x"), 'w').write("x");
        CHECK(fs::mv(d1, d2) == true);
        CHECK(fs::file(fs::path_join(d2, "inner", "x"), 'r').read_all() == "x");
    }

    SECTION("copy_file")
    {
        const std::string s = fs::path_join(td.path(), "s.bin");
        const std::string t = fs::path_join(td.path(), "t.bin");
        std::string big(300 * 1024, 'k');  // 大于缓冲区，测多轮拷贝
        {
            fs::file fw;
            REQUIRE(fw.open(s, 'w') == true);
            fw.write(big);
        }
        CHECK(fs::copy_file(s, t) == true);
        CHECK(fs::fsize(t) == TO_LLONG(big.size()));
        CHECK(fs::copy_file(fs::path_join(td.path(), "no_src"), t) == false);
    }
}

TEST_CASE("fs symlink")
{
    fs::TempDir td(".", "yy_test_fs_link_");
    REQUIRE(td.ok());

    // 相对 target 以链接所在目录为基准解析（POSIX 语义），
    // 测试与 TempDir 同目录，需用绝对路径避免悬空链接
    const std::string base = fs::path_join(os::cwd(), td.path());
    const std::string target = fs::path_join(base, "real.txt");
    const std::string link = fs::path_join(base, "link.txt");
    fs::file(target, 'w').write("target-content");

    // Windows 无管理员/开发者模式权限时创建失败，动态跳过断言
    if (fs::symlink(target, link))
    {
        CHECK(fs::exists(link) == true);
        CHECK(fs::file(link, 'r').read_all() == "target-content");
        // 删除链接不影响目标
        CHECK(fs::remove_file(link) == true);
        CHECK(fs::exists(link) == false);
        CHECK(fs::exists(target) == true);
    }
    else
    {
        WARN("symlink not permitted on this platform, skipped");
    }
}

TEST_CASE("fs temp file and dir")
{
    fs::TempDir base(".", "yy_test_fs_tmp_");
    REQUIRE(base.ok());

    SECTION("temp_file unique")
    {
        const std::string t1 = fs::temp_file(base.path(), "tf_");
        const std::string t2 = fs::temp_file(base.path(), "tf_");
        CHECK(t1.empty() == false);
        CHECK(t2.empty() == false);
        CHECK(t1 != t2);
        CHECK(fs::is_file(t1) == true);  // 已创建且句柄已关闭
        CHECK(fs::is_file(t2) == true);
        CHECK(fs::basename(t1).find("tf_") == 0);
        fs::remove_file(t1);
        fs::remove_file(t2);
    }

    SECTION("temp_dir unique")
    {
        const std::string d1 = fs::temp_dir(base.path(), "td_");
        const std::string d2 = fs::temp_dir(base.path(), "td_");
        CHECK(d1.empty() == false);
        CHECK(d2.empty() == false);
        CHECK(d1 != d2);
        CHECK(fs::is_dir(d1) == true);
        CHECK(fs::is_dir(d2) == true);
        fs::rm_r(d1);
        fs::rm_r(d2);
    }

    SECTION("TempDir RAII recursive cleanup")
    {
        std::string inner;
        {
            fs::TempDir td(base.path(), "raii_");
            REQUIRE(td.ok());
            inner = td.path();
            REQUIRE(fs::mkdir_p(fs::path_join(inner, "a", "b")) == true);
            fs::file(fs::path_join(inner, "a", "b", "keep"), 'w').write("k");
        }  // 析构 rm_r
        CHECK(fs::exists(inner) == false);
    }

    SECTION("TempFile RAII cleanup")
    {
        std::string f;
        {
            fs::TempFile tf(base.path(), "raii_");
            REQUIRE(tf.ok());
            f = tf.path();
            CHECK(fs::is_file(f) == true);
        }  // 析构删除
        CHECK(fs::exists(f) == false);
    }
}

TEST_CASE("os module")
{
    CHECK(os::pid() > 0);
    CHECK(os::cpunum() > 0);
    CHECK(os::pagesize() > 0);
    CHECK(os::cwd().empty() == false);
    CHECK(os::homedir().empty() == false);
    CHECK(os::exename().empty() == false);
    CHECK(os::exepath().find(os::exename()) != std::string::npos);
    CHECK(os::exedir().empty() == false);

    SECTION("env")
    {
        CHECK(os::env_set("YY_TEST_ENV", "hello42") == true);
        CHECK(os::env_get("YY_TEST_ENV") == "hello42");
        CHECK(os::env_del("YY_TEST_ENV") == true);
        CHECK(os::env_get("YY_TEST_ENV").empty() == true);
        CHECK(os::env_get("").empty() == true);
    }

    SECTION("sleep_ms")
    {
        const int64_t t0 = yy::GetMilliSecondsCount();
        os::sleep_ms(30);
        CHECK(yy::GetMilliSecondsCount() - t0 >= 25);
        os::sleep_ms(0);
        os::sleep_ms(-1);  // 无副作用
    }
}
