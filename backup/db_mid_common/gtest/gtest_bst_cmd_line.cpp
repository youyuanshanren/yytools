#include <gtest/gtest.h>

#include "bst_cmd_line.h"

using namespace db;

std::vector<std::string> cmd_line_group = {"/home/test.exe", "--help",
                                           "--verison", "--depth=100",
                                           "--testversion=1.1.1"};

CmdLineParser parser(cmd_line_group);

TEST(case1, value)
{
    EXPECT_EQ(true, parser.has("--help"));

    EXPECT_EQ(true, parser.has("--depth"));

    EXPECT_EQ(atoi(parser["--depth"].c_str()), 100);

    EXPECT_EQ(parser.has("--testversion"), true);
    EXPECT_STREQ(parser["--testversion"].c_str(), "1.1.1");

    EXPECT_EQ(parser.has("xxxx"), false);
}

TEST(case2, value)
{
    EXPECT_EQ(parser.getArg(false, "--help"), true);

    EXPECT_EQ(100, parser.getArg(0, "--depth"));

    EXPECT_EQ(parser.getArg(std::string{}, "--testversion").c_str(), "1.1.1");

    EXPECT_EQ(parser.getArg(false, "xxxx"), false);
}
