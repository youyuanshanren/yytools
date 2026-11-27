#include <string>

#include "yy/fs.h"
#include "yy/settings.h"

#define CATCH_CONFIG_MAIN
#include "catch.hpp"

using namespace yy;

TEST_CASE("settings in memory get set")
{
    IniSettings cfg;

    SECTION("string int bool double")
    {
        cfg.set_string("name", "meter");
        cfg.set_int("port", 502);
        cfg.set_bool("enable", true);
        cfg.set_double("ratio", 0.25);
        CHECK(cfg.get_string("name") == "meter");
        CHECK(cfg.get_int("port") == 502);
        CHECK(cfg.get_bool("enable") == true);
        CHECK(cfg.get_double("ratio") == 0.25);
    }

    SECTION("section.key syntax")
    {
        cfg.set_string("device.id", "SN001");
        cfg.set_int("device.baud", 9600);
        cfg.set_bool("device.debug", false);
        CHECK(cfg.get_string("device.id") == "SN001");
        CHECK(cfg.get_int("device.baud") == 9600);
        CHECK(cfg.get_bool("device.debug") == false);
        CHECK(cfg.contains("device.baud") == true);
        CHECK(cfg.contains("baud") == false);  // 默认节里没有
        CHECK(cfg.sections().size() == 1);
        CHECK(cfg.sections()[0] == "device");
    }

    SECTION("missing keys return defaults")
    {
        CHECK(cfg.get_string("no.key", "dft") == "dft");
        CHECK(cfg.get_int("no.key", -7) == -7);
        CHECK(cfg.get_bool("no.key", true) == true);
        CHECK(cfg.get_double("no.key", 1.5) == 1.5);
        CHECK(cfg.contains("no.key") == false);
    }

    SECTION("unparsable values return defaults")
    {
        cfg.set_string("a", "abc");
        cfg.set_string("b", "12abc");
        cfg.set_string("c", "");
        CHECK(cfg.get_int("a", 9) == 9);
        CHECK(cfg.get_int("b", 9) == 9);   // 尾随字符拒绝
        CHECK(cfg.get_int("c", 9) == 9);
        CHECK(cfg.get_double("a", 2.5) == 2.5);
        CHECK(cfg.get_bool("a", true) == true);  // 非法布尔 → 默认
    }

    SECTION("bool text variants")
    {
        cfg.set_string("t1", "TRUE");
        cfg.set_string("t2", "yes");
        cfg.set_string("t3", "1");
        cfg.set_string("f1", "Off");
        cfg.set_string("f2", "0");
        CHECK(cfg.get_bool("t1") == true);
        CHECK(cfg.get_bool("t2") == true);
        CHECK(cfg.get_bool("t3") == true);
        CHECK(cfg.get_bool("f1") == false);
        CHECK(cfg.get_bool("f2") == false);
    }

    SECTION("remove_key and clear")
    {
        cfg.set_string("device.id", "SN001");
        cfg.set_string("device.baud", "9600");
        cfg.set_string("name", "root");
        CHECK(cfg.remove_key("device.baud") == true);
        CHECK(cfg.contains("device.id") == true);
        CHECK(cfg.remove_key("device.baud") == false);  // 已不存在
        CHECK(cfg.remove_key("no.key") == false);
        cfg.remove_key("device.id");
        CHECK(cfg.sections().empty() == true);  // 空节被移除
        cfg.clear();
        CHECK(cfg.contains("name") == false);
    }

    SECTION("invalid keys ignored")
    {
        cfg.set_string("", "v");        // 空键
        cfg.set_string("sec.", "v");    // 键名为空
        CHECK(cfg.contains("") == false);
        CHECK(cfg.contains("sec.") == false);
    }
}

TEST_CASE("settings save load roundtrip")
{
    fs::TempDir td(".", "yy_test_settings_");
    REQUIRE(td.ok());
    const std::string path = fs::path_join(td.path(), "app.ini");

    SECTION("full roundtrip")
    {
        IniSettings cfg(path);
        cfg.set_string("name", "meter-01");
        cfg.set_int("port", 502);
        cfg.set_bool("enable", true);
        cfg.set_double("ratio", 0.5);
        cfg.set_string("device.id", "SN2026");
        cfg.set_int("device.baud", 9600);
        REQUIRE(cfg.save() == true);
        CHECK(fs::is_file(path) == true);

        IniSettings cfg2;
        CHECK(cfg2.load(path) == true);
        CHECK(cfg2.get_string("name") == "meter-01");
        CHECK(cfg2.get_int("port") == 502);
        CHECK(cfg2.get_bool("enable") == true);
        CHECK(cfg2.get_double("ratio") == 0.5);
        CHECK(cfg2.get_string("device.id") == "SN2026");
        CHECK(cfg2.get_int("device.baud") == 9600);
        CHECK(cfg2.contains("name") == true);
        CHECK(cfg2.contains("device.id") == true);

        const StringList secs = cfg2.sections();
        REQUIRE(secs.size() == 1);
        CHECK(secs[0] == "device");
    }

    SECTION("save creates missing directories")
    {
        const std::string deep = fs::path_join(td.path(), "conf", "sub", "dev.ini");
        IniSettings cfg(deep);
        cfg.set_string("addr", "192.168.1.10");
        CHECK(cfg.save() == true);
        CHECK(fs::is_file(deep) == true);
        CHECK(IniSettings(deep).get_string("addr") == "192.168.1.10");
    }

    SECTION("load missing file keeps path for later save")
    {
        const std::string p2 = fs::path_join(td.path(), "new.ini");
        CHECK(fs::exists(p2) == false);
        IniSettings cfg(p2);  // 文件不存在 → 空配置
        CHECK(cfg.get_string("k", "dft") == "dft");
        cfg.set_int("k", 123);
        CHECK(cfg.save() == true);  // path 已记录，可直接保存
        CHECK(IniSettings(p2).get_int("k") == 123);
    }

    SECTION("double precision roundtrip")
    {
        IniSettings cfg(path);
        const double v = 3.141592653589793;
        cfg.set_double("pi", v);
        REQUIRE(cfg.save() == true);
        CHECK(IniSettings(path).get_double("pi") == v);  // %.17g 精确往返
    }
}

TEST_CASE("settings parse ini text")
{
    fs::TempDir td(".", "yy_test_settings_parse_");
    REQUIRE(td.ok());

    SECTION("comments sections and trim")
    {
        const std::string path = fs::path_join(td.path(), "raw.ini");
        {
            fs::file f(path, 'w');
            f.write("; top comment\n"
                    "# another comment\n"
                    "\n"
                    "root = bare\n"
                    "[server]\n"
                    "host = 10.0.0.1\n"
                    "port=8080\n"
                    "  spaced  =  value  \n"
                    "[client]\n"
                    "timeout=5\n");
        }
        IniSettings cfg;
        CHECK(cfg.load(path) == true);
        CHECK(cfg.get_string("root") == "bare");
        CHECK(cfg.get_string("server.host") == "10.0.0.1");
        CHECK(cfg.get_int("server.port") == 8080);
        CHECK(cfg.get_string("server.spaced") == "value");  // 值已 trim
        CHECK(cfg.get_int("client.timeout") == 5);
        const StringList secs = cfg.sections();
        REQUIRE(secs.size() == 2);
        CHECK(secs[0] == "client");
        CHECK(secs[1] == "server");
    }

    SECTION("comments are lost after save (documented)")
    {
        const std::string path = fs::path_join(td.path(), "cmt.ini");
        {
            fs::file f(path, 'w');
            f.write("; comment line\n# hash comment\nk=v\n");
        }
        IniSettings cfg(path);
        CHECK(cfg.get_string("k") == "v");
        REQUIRE(cfg.save() == true);
        // 注释行不保留（文档化限制），键值往返正常
        const std::string saved = fs::file(path, 'r').read_all();
        CHECK(saved.find("comment") == std::string::npos);
        CHECK(IniSettings(path).get_string("k") == "v");
    }

    SECTION("value keeps colon and equals")
    {
        const std::string path = fs::path_join(td.path(), "val.ini");
        {
            fs::file f(path, 'w');
            f.write("url=http://a.b?x=1\n");
        }
        IniSettings cfg(path);
        // 按第一个 '=' 分割，其余 '=' 属于值
        CHECK(cfg.get_string("url") == "http://a.b?x=1");
    }

    SECTION("load failure on bad path")
    {
        IniSettings cfg;
        CHECK(cfg.load(fs::path_join(td.path(), "not_exist.ini")) == false);
        CHECK(cfg.get_string("k", "dft") == "dft");
        // path 已记录，load 失败后仍可首次 save 建文件（设计行为）
        CHECK(cfg.save() == true);
        CHECK(fs::is_file(fs::path_join(td.path(), "not_exist.ini")) == true);
    }
}
