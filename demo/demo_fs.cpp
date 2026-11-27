#include <iostream>
#include <string>

#include "yy/fs.h"
#include "yy/os.h"

using namespace yy;

int main()
{
    std::cout << "=== File System Utilities Demo ===" << std::endl;

    // RAII 临时目录隔离演示区，析构自动 rm_r，不污染仓库
    fs::TempDir work(".", "yy_demo_fs_");
    if (!work.ok())
    {
        std::cout << "create temp dir failed" << std::endl;
        return 1;
    }
    const std::string& root = work.path();
    std::cout << "\n[Test 0] TempDir: " << root << std::endl;

    // 测试1: file 五种打开模式 'r'/'w'/'a'/'m'/'+'
    std::cout << "\n[Test 1] file modes" << std::endl;
    {
        const std::string path = fs::path_join(root, "f1.txt");

        fs::file fw;
        std::cout << "  'w' create: " << fw.open(path, 'w') << std::endl;
        fw.write("hello ");
        fw.write(std::string("world"));
        fw.close();

        fs::file fa;
        fa.open(path, 'a');  // 追加
        fa.write("!\n");
        fa.close();

        fs::file fplus;
        fplus.open(path, '+');  // 读写，截断重建
        fplus.write("hello again");
        fplus.seek(0, 'b');
        char buf[64] = {0};
        const size_t n = fplus.read(buf, sizeof(buf) - 1);
        std::cout << "  '+' read back: '" << buf << "' (" << n << " bytes)" << std::endl;
        std::cout << "  '+' size: " << fplus.size() << std::endl;
        fplus.close();

        fs::file fm;
        const bool ok = fm.open(path, 'm');  // 读写保留内容，不创建
        std::cout << "  'm' open existing: " << ok << std::endl;
        if (ok)
        {
            fm.seek(6, 'b');
            fm.write("AGAIN");
        }
        fm.close();

        const std::string miss = fs::path_join(root, "not_exist.txt");
        fs::file fmiss;
        std::cout << "  'm' open missing (should be 0): "
                  << fmiss.open(miss, 'm') << std::endl;

        fs::file fr;
        fr.open(path, 'r');
        std::cout << "  'r' read_all: '" << fr.read_all() << "'" << std::endl;
    }

    // 测试2: dir 目录遍历
    std::cout << "\n[Test 2] dir iteration" << std::endl;
    {
        const std::string sub = fs::path_join(root, "d1");
        fs::mkdir(sub);
        fs::file f;
        f.open(fs::path_join(sub, "a.txt"), 'w');
        f.write("a");
        f.open(fs::path_join(sub, "b.log"), 'w');
        f.write("b");

        fs::dir d;
        std::cout << "  open " << sub << ": " << d.open(sub) << std::endl;
        for (const auto& e : d)
        {
            std::cout << "  entry: " << e.name
                      << (e.is_dir ? " [dir]" : " [file]") << std::endl;
        }
    }

    // 测试3: mkdir / mkdir_p / copy_file / mv / rm_r
    std::cout << "\n[Test 3] mkdir_p / copy_file / mv / rm_r" << std::endl;
    {
        const std::string deep = fs::path_join(root, "l1", "l2", "l3");
        std::cout << "  mkdir_p " << deep << ": " << fs::mkdir_p(deep) << std::endl;
        std::cout << "  is_dir: " << fs::is_dir(deep) << std::endl;

        const std::string src = fs::path_join(deep, "src.txt");
        const std::string dst = fs::path_join(deep, "dst.txt");
        fs::file(src, 'w').write("copy me");
        std::cout << "  copy_file: " << fs::copy_file(src, dst) << std::endl;
        fs::file r;
        r.open(dst, 'r');
        std::cout << "  dst content: '" << r.read_all() << "'" << std::endl;
        // Windows 不允许重命名/删除仍被打开的文件（POSIX 允许），
        // 后续 mv / rm_r 前必须显式关闭读句柄，否则会失败
        r.close();

        const std::string moved = fs::path_join(deep, "moved.txt");
        std::cout << "  mv dst -> moved: " << fs::mv(dst, moved) << std::endl;
        std::cout << "  old exists(0): " << fs::exists(dst)
                  << ", moved exists(1): " << fs::exists(moved) << std::endl;

        // 整棵目录递归删除
        const std::string tree = fs::path_join(root, "l1");
        std::cout << "  rm_r tree: " << fs::rm_r(tree)
                  << ", still exists(0): " << fs::exists(tree) << std::endl;
    }

    // 测试4: symlink（相对 target 以链接所在目录为基准解析，用绝对路径演示）
    std::cout << "\n[Test 4] symlink" << std::endl;
    {
        const std::string base = fs::path_join(os::cwd(), root);
        const std::string target = fs::path_join(base, "real.txt");
        fs::file(target, 'w').write("target");
        const std::string link = fs::path_join(base, "link.txt");
        if (fs::symlink(target, link))
        {
            std::cout << "  symlink created, link exists: " << fs::exists(link)
                      << ", read via link: '" << fs::file(link, 'r').read_all()
                      << "'" << std::endl;
            // 删除链接不影响目标
            fs::remove_file(link);
            std::cout << "  after remove link, target exists: "
                      << fs::exists(target) << std::endl;
        }
        else
        {
            std::cout << "  symlink failed (Windows 需管理员/开发者模式，跳过)"
                      << std::endl;
        }
    }

    // 测试5: path 工具
    std::cout << "\n[Test 5] path tools" << std::endl;
    {
        std::cout << "  path_join: "
                  << fs::path_join(std::string("/tmp"), "a", "b.txt") << std::endl;
        std::cout << "  norm a/./b/../c : " << fs::norm("a/./b/../c") << std::endl;
        std::cout << "  norm /x/../y/.. : " << fs::norm("/x/../y/..") << std::endl;
        std::cout << "  norm ../a : " << fs::norm("../a") << std::endl;
        std::cout << "  basename: " << fs::basename("/data/log/app.log")
                  << ", dirname: " << fs::dirname("/data/log/app.log") << std::endl;
        std::cout << "  extname: '" << fs::extname("/a/b/c.tar.gz") << "', '"
                  << fs::extname(".hidden") << "'" << std::endl;
    }

    // 测试6: 临时文件/临时目录
    std::cout << "\n[Test 6] temp_file / temp_dir / TempFile" << std::endl;
    {
        const std::string tf = fs::temp_file(root, "demo_");
        std::cout << "  temp_file: " << tf << " (exists: " << fs::exists(tf)
                  << ")" << std::endl;
        fs::remove_file(tf);

        const std::string td = fs::temp_dir(root, "dt_");
        std::cout << "  temp_dir: " << td << " (is_dir: " << fs::is_dir(td)
                  << ")" << std::endl;
        fs::rm_r(td);

        fs::TempFile guard(root, "auto_");
        std::cout << "  TempFile: " << guard.path()
                  << ", exists: " << fs::exists(guard.path()) << std::endl;
        std::cout << "  (TempFile 析构时自动删除)" << std::endl;
    }

    // 测试7: get_info / StatInfo 与 fsize/mtime
    std::cout << "\n[Test 7] StatInfo" << std::endl;
    {
        const std::string p = fs::path_join(root, "info.txt");
        fs::file(p, 'w').write("0123456789");
        const fs::StatInfo info = fs::get_info(p);
        std::cout << "  exist: " << info.exist << ", is_file: " << info.is_file
                  << ", size: " << info.size
                  << ", mtime_sec: " << info.mtime_sec
                  << ", fsize: " << fs::fsize(p)
                  << ", mtime: " << fs::mtime(p) << std::endl;
        const fs::StatInfo miss = fs::get_info(fs::path_join(root, "none.bin"));
        std::cout << "  missing file -> exist: " << miss.exist << std::endl;
    }

    // 测试8: os 模块信息
    std::cout << "\n[Test 8] os info" << std::endl;
    {
        std::cout << "  pid: " << os::pid() << ", cpunum: " << os::cpunum()
                  << ", pagesize: " << os::pagesize() << std::endl;
        std::cout << "  cwd: " << os::cwd() << std::endl;
        std::cout << "  exepath: " << os::exepath() << std::endl;
        std::cout << "  exedir: " << os::exedir() << ", exename: "
                  << os::exename() << std::endl;
        std::cout << "  homedir: " << os::homedir() << std::endl;

        os::env_set("YY_DEMO_VAR", "hello_env");
        std::cout << "  env YY_DEMO_VAR: " << os::env_get("YY_DEMO_VAR")
                  << std::endl;
        os::env_del("YY_DEMO_VAR");
        std::cout << "  after del: '" << os::env_get("YY_DEMO_VAR") << "'"
                  << std::endl;
    }

    std::cout << "\n=== File System demo completed! ===" << std::endl;
    return 0;
}
