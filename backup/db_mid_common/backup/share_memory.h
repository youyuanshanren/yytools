/**
* Copyright (c) Chengdu HSAE
* All rights reserved.
*------------------------------------------------------------------------------
* \file sharememory.h
* \brief contains various modules
*------------------------------------------------------------------------------
* \author WangYongliang:  youyuanshanren@163.com
* \date   2019-2-28 16:18:21
*******************************************************************************/

#include "global_macro.h"
#include <string>

class CShareMemory
{
    DELETE_COPY_MOVE( CShareMemory );

public:
    CShareMemory() {}
    ~CShareMemory();

    void* Init( const char* name, size_t size);

    bool IsCreate() const { return _bCreate; }

    bool Release();

private:
    std::string _name;
    int _fd = 0;
    size_t _buffSize = 0;
    void* _shmptr = nullptr;
    bool _bCreate = true;
};









