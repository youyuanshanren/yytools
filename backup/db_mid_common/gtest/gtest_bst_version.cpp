#include <gtest/gtest.h>

#include "bst_version.h"

TEST(version_test, case1)
{
    db::Version v1(0, 1);
    EXPECT_STREQ(v1.getVersion().c_str(), "0.1");

    db::Version v2(0, 1, 1);
    EXPECT_STREQ(v2.getVersion().c_str(), "0.1.1");

    db::Version v3(1, 1, 1, 1);
    EXPECT_STREQ(v3.getVersion().c_str(), "1.1.1.1");

    db::Version v4;
    v4.setVersion("1.1.1.0.sdkflja;lkd");
    EXPECT_STREQ(v4.getVersion().c_str(), "1.1.1.0");

    db::Version v5;
    EXPECT_EQ(v5.setVersion("adsfaadfal"), false);

    db::Version v6;
    v6.setVersion("0", "1", "1");
    EXPECT_STREQ(v6.getVersion().c_str(), "0.1.1");

    EXPECT_EQ(v2 > v1, true);
    EXPECT_EQ(v3 > v2, true);
    EXPECT_EQ(v4 < v3, true);
    EXPECT_EQ(v6 == v2, true);
}
