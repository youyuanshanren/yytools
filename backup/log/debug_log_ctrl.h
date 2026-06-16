/*******************************************************************************
 * @copyright
 * Copyright (c) 2024 DashChip Technology Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice,
 * this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice,
 * this list of conditions and the following disclaimer in the documentation
 * and/or other materials provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors
 * may be used to endorse or promote products derived from this software without
 * specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 * *****************************************************************************
 * @brief
 * @file    debug_log_ctrl.h
 * @author
 * @version 0.0.1
 * @date    2025-07-25
 * *****************************************************************************
 * @remarks
 ******************************************************************************/

#ifndef DEBUG_LOG_CTRL_H
#define DEBUG_LOG_CTRL_H

#include <QString>

class DebugLogCtrl
{
    Q_DISABLE_COPY_MOVE( DebugLogCtrl )

public:
    DebugLogCtrl() = default;
    DebugLogCtrl( qint32 level, const QString& path );
    ~DebugLogCtrl();

    /**
     * @brief setPath
     * @param path :log saving path
     */
    static void setPath( const QString& path );

    /**
     * @brief setSaveLevel
     * @param level : 0~4, 0:debug 1:warning 2:critica 3:fatal 4:info
     */
    static void setSaveLevel( qint32 level );

    /**
     * @brief setOutput
     * @param bOut
     */
    static void setOutput( bool bOut );

    /**
     * @brief setSaveLogFile
     * @param bSave
     */
    static void setSaveLogFile( bool bSave );

    /**
     * @brief The NameType enum
     */
    enum NameType : quint8
    {
        Name_Fixed,       // e.g install.log, Unlimited file size
        Name_FixedOrder,  // e.g install_0.log install_1.log
        Name_Date,        // e.g pes_20221124.log, Unlimited file size
        Name_DateTime,    // e.g pes_20221124_101010.log
    };

    /**
     * @brief setFileName
     * @param type =Name_Fixed, setChangeFileType, setFileMaxSize,setMaxFileNum
     *              don't work
     * @param prefix
     */
    static void setFileName( NameType type, QString prefix = "" );

    /**
     * @brief setFileMaxSizeF
     * @param bytes
     */
    static void setFileMaxSize( qint64 bytes );

    /**
     * @brief setMaxFileNum
     * @param num
     */
    static void setMaxFileNum( quint32 num );

    /**
     * @brief setWriteImmediately
     * @param enable
     */
    static void setWriteImmediately( bool enable );

    /**
     * @brief Called after the above function
     */
    static void Init();

    /**
     * @brief Refresh the file immediately
     */
    static void flush();
};

#endif  // DEBUG_LOG_CTRL_H
