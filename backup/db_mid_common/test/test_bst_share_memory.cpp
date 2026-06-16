#include <thread>

#include "bst_mid_common"

#define CATCH_CONFIG_RUNNER
#include "catch.hpp"

using namespace std;
using namespace db;
using namespace Catch;
using namespace Matchers;

#define SIZE 1024
#define MEM_KEY "123456"

#pragma pack(1)

struct DataPack1
{
    unsigned char a;
    long long b;
};

#pragma pack()

#pragma pack(8)

struct DataPack8
{
    unsigned char a;
    long long b;
};

#pragma pack()

struct TestData
{
    DataPack1 d1;
    DataPack8 d8;
};

namespace {
bool gSingleprocess = true;
bool gCrush = false;
bool gbWriter = false;
bool gIsCreate;
uint32_t gWriteCounts;
uint32_t gReadCounts;
uint32_t gTimer;
char* shmptr = nullptr;
}  // namespace

void writeData()
{
    bstInfo("Writing data...");
    uint32_t times = 0;
    while (--gWriteCounts > 0)
    {
        TestData* data = (TestData*)shmptr;
        data->d1.a = ++times;
        data->d1.b = gWriteCounts;
        data->d8.a = times;
        data->d8.b = gWriteCounts;
        bstInfo("write: d1.a=d2.a:%u, d1.b=d2.b:%u", times, gWriteCounts);
        this_thread::sleep_for(chrono::milliseconds(gTimer));
    }
}

void readData()
{
    uint32_t sleep_time = TO_UINT(gTimer / 2);
    bstInfo("Reading data...");
    while (--gReadCounts > 0)
    {
        TestData* data = (TestData*)shmptr;
        TestData temp = *data;

        bstInfo("read: d1.a=%u ,d2.a=%u, d1.b=%llu, d2.b:%llu", temp.d1.a,
                temp.d8.a, temp.d1.b, temp.d8.b);
        this_thread::sleep_for(chrono::milliseconds(sleep_time));
    }
}

TEST_CASE("test single process")
{
    if (!gCrush && gSingleprocess)
    {
        bstInfo("Running in single process mode");
        thread write(writeData);
        thread read(readData);
        write.join();
        read.join();
    }

    CHECK(1 == 1);
}

TEST_CASE("test multiprocess")
{
    if (!gCrush && !gSingleprocess)
    {
        gbWriter ? writeData() : readData();
        CHECK(1 == 1);
    }
}

TEST_CASE("test crash")
{
    if (gCrush)
    {
        bstInfo("Running crash mode");
        thread write(writeData);
        thread read(readData);
        write.join();
        read.join();
        throw "test crash";
    }
    CHECK(1 == 1);
}

int main(int argc, const char* argv[])
{
    CmdLineParser cmdline(argc, argv);
    bstLogLevel(db::Level_All);

    gSingleprocess = cmdline.getArg(true, "--single", "-s");
    gCrush = cmdline.getArg(false, "--crush", "-c");
    gbWriter = cmdline.getArg(false, "--write", "-s");
    gWriteCounts = cmdline.getArg(100U, "--num", "-n");
    gReadCounts = gWriteCounts * 2;
    gTimer = cmdline.getArg(50U, "--time", "-t");

    bstInfo(gbWriter ? "current writer!" : "current reader!");

    PosixShareMemory shareM;
    shmptr = (char*)shareM.init(MEM_KEY, SIZE);
    if (shmptr == nullptr)
    {
        bstError("share memory not found");
        return -1;
    }

    gIsCreate = shareM.isCreate();
    bstInfo(gIsCreate ? "shared memory is created"
                      : "shared memory has created");

    bstInfo("parent:pid is %d,share memory from %lx to %lx \n", getpid(),
            (unsigned long)shmptr, (unsigned long)((char*)shmptr + SIZE));

    // int result = Catch::Session().run(argc, argv);
    int result = Catch::Session().run(1, argv);
    shareM.release();

    return result;
}
