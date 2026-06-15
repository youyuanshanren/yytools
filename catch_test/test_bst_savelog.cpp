#include <thread>

#include "bst_debug_log.h"

#define CATCH_CONFIG_MAIN
#include "catch.hpp"

using namespace std;
using namespace db;
using namespace Catch;
using namespace Matchers;

void init()
{
    MsgLogCfg cfg;
    cfg.file_name_prefix = "test_debug";
    cfg.name_type = Name_FixedOrder;
    cfg.file_path = "/tmp/bstlog";
    cfg.max_file_size = 10000;
    cfg.max_files_num = 5;

    // MessageLoggerCtrl::setGlobalCategory("test");
    MessageLoggerCtrl::setOutType(Out_All);
    MessageLoggerCtrl::setMsgLogCfg(cfg);
}

void wirtelog()
{
    for (auto i = 0; i < 1000; ++i)
    {
        bstFatal("bFatal:%s %d", "ssss", 12334);
        bstCritica("bCritica");
        bstError("bError");
        bstWarning("bWarning");
        bstNotice("bNotice");
        bstInfo("bInfo");
        bstDebug("bDebug");
        bstTrace("bTrace");
        this_thread::sleep_for(500ms);
    }
}

TEST_CASE("simple debug")
{
    init();
    wirtelog();
    MessageLoggerCtrl::flush();
    CHECK(1 == 1);
}
