
#define DEFINE_MOD_NAME "test"
#include <gtest/gtest.h>

#include "bst_debug_log.h"

using namespace std;
using namespace db;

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

TEST(set, all)
{
    MessageLoggerCtrl::setGlobalCategory("debug");
    MessageLoggerCtrl::setLevel(Level_All);
    testBstDebug();
    EXPECT_EQ(1, 1);
}

TEST(set, none)
{
    MessageLoggerCtrl::setLevel(Level_None);
    testBstDebug();
    EXPECT_EQ(1, 1);
}

TEST(setUserMessageHandler, all)
{
    MessageLoggerCtrl::setLevel(Level_All);
    auto userfun = [](OutputDataPtr ptr) {
        printf("user fun call!\n user_str:%s\n head:%s\n",
               ptr->user_str.c_str(), ptr->head.c_str());
    };

    MessageLoggerCtrl::setUserMessageHandler(userfun);
    testBstDebug();
    EXPECT_EQ(1, 1);
}
