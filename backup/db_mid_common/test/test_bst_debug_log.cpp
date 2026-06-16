
#define DEFINE_MOD_NAME "test"
#include "bst_debug_log.h"

#define CATCH_CONFIG_MAIN
#include "catch.hpp"

using namespace std;
using namespace db;
using namespace Catch;
using namespace Matchers;

inline void testBstDebug()
{
    bstFatal("bstFatal:%s %d", "ssss", 12334);
    bstCritica("bstCritica");
    bstError("bstError");
    bstWarning("bstWarning");
    bstNotice("bstNotice");
    bstInfo("bstInfo");
    bstDebug("bstDebug");
    bstTrace("bstTrace");
}

TEST_CASE("setGlobalCategory")
{
    MessageLoggerCtrl::setGlobalCategory("debug");
    MessageLoggerCtrl::setLevel(Level_All);
    testBstDebug();
    CHECK(1 == 1);
}

TEST_CASE("case")
{
    SECTION("print none")
    {
        MessageLoggerCtrl::setLevel(Level_None);
        testBstDebug();
        CHECK(1 == 1);
    }

    SECTION("print warninng")
    {
        testBstDebug();
        CHECK(1 == 1);
    }
}

TEST_CASE("setUserMessageHandler")
{
    // MessageLoggerCtrl::setGlobalCategory("userhandler");
    MessageLoggerCtrl::setLevel(Level_All);
    SECTION("user print only")
    {
        auto userfun = [](OutputDataPtr ptr) {
            printf("user fun call!\n user_str:%s\n head:%s\n",
                   ptr->user_str.c_str(), ptr->head.c_str());
        };

        MessageLoggerCtrl::setUserMessageHandler(userfun);

        testBstDebug();
        CHECK(1 == 1);
    }

    SECTION("user print && default print")
    {
        auto userfun = [](OutputDataPtr ptr) {
            printf("user fun call!\n user_str:%s\n head:%s\n",
                   ptr->user_str.c_str(), ptr->head.c_str());
        };

        MessageLoggerCtrl::setUserMessageHandler(userfun);
        testBstDebug();
        CHECK(1 == 1);
    }

    CHECK(1 == 1);
}
