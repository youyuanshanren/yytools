/************************************************************************
 * @copyright Copyright (c) 2023 Chengdu BTS
 *            All rights reserved.
 * **********************************************************************
 * @brief
 * @file version.h
 * @author  yongliang.wang (youyuanshanren@163.com)
 * @version 0.0.1
 * @date    2023-04-04 16:12
 * **********************************************************************
 * @remarks
 ************************************************************************/
#pragma once

#include <cstdint>
#include <iostream>
#include <string>

#include "yy/export.h"

namespace yy {

/************************************************************************
 * @brief   Version str
 * @date    2023-04-21 15:46
 * **********************************************************************
 * @remarks
 ************************************************************************/
class YY_API Version
{
public:
    enum class FormatType : unsigned char
    {
        MAJ_MIN,
        // e.g 1.1
        MAJ_MIN_PAT,
        // e.g 1.1.1
        MAJ_MIN_PAT_BUI,
        // e.g 1.1.1.1
        MAX,
    };

    explicit Version() = default;

    /************************************************************************
     * @brief   Construct a new Version object
     * @param   major
     * @param   minor
     * @date    2023-04-04 16:09
     * **********************************************************************
     * @remarks
     ************************************************************************/
    explicit Version(int32_t major, int32_t minor);

    /************************************************************************
     * @brief   Construct a new Version object
     * @param   major
     * @param   minor
     * @param   patch
     * @date    2023-04-04 16:09
     * **********************************************************************
     * @remarks
     ************************************************************************/
    explicit Version(int32_t major, int32_t minor, int32_t patch);

    /************************************************************************
     * @brief   Construct a new Version object
     * @param   major
     * @param   minor
     * @param   patch
     * @param   build
     * @date    2023-04-04 16:09
     * **********************************************************************
     * @remarks
     ************************************************************************/
    explicit Version(int32_t major, int32_t minor, int32_t patch,
                     int32_t build);

    /************************************************************************
     * @brief   Set the Version object
     * @param   major
     * @param   minor
     * @date    2023-04-04 16:09
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void setVersion(int32_t major, int32_t minor);

    /************************************************************************
     * @brief   Set the Version object
     * @param   major
     * @param   minor
     * @param   patch
     * @date    2023-04-04 16:10
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void setVersion(int32_t major, int32_t minor, int32_t patch);

    /************************************************************************
     * @brief   Set the Version object
     * @param   major
     * @param   minor
     * @param   patch
     * @param   build
     * @date    2023-04-04 16:10
     * **********************************************************************
     * @remarks
     ************************************************************************/
    void setVersion(int32_t major, int32_t minor, int32_t patch, int32_t build);

    /************************************************************************
     * @brief   Set the Version object
     * @param   major
     * @param   minor
     * @param   patch
     * @return  true
     * @return  false
     * @date    2023-04-04 16:10
     * **********************************************************************
     * @remarks
     ************************************************************************/
    bool setVersion(const std::string& major, const std::string& minor,
                    const std::string& patch);

    /************************************************************************
     * @brief   Set the Version object
     * @param   str_ver
     * @return  true
     * @return  false
     * @date    2023-04-04 16:10
     * **********************************************************************
     * @remarks
     ************************************************************************/
    bool setVersion(const std::string& str_ver);

    /************************************************************************
     * @brief   Get the Version object
     * @return  std::string
     * @date    2023-04-04 16:11
     * **********************************************************************
     * @remarks
     ************************************************************************/
    [[nodiscard]] std::string getVersion() const { return _version; }

    /************************************************************************
     * @brief
     * @param   other
     * @return  true
     * @return  false
     * @date    2023-04-04 16:10
     * **********************************************************************
     * @remarks
     ************************************************************************/
    bool operator>(const Version& other) const;

    /************************************************************************
     * @brief
     * @param   other
     * @return  true
     * @return  false
     * @date    2023-04-04 16:10
     * **********************************************************************
     * @remarks
     ************************************************************************/
    bool operator<(const Version& other) const;

    /************************************************************************
     * @brief
     * @param   other
     * @return  true
     * @return  false
     * @date    2023-04-04 16:10
     * **********************************************************************
     * @remarks
     ************************************************************************/
    bool operator==(const Version& other) const;

    /************************************************************************
     * @brief
     * @param   output
     * @param   ver
     * @return  std::ostream&
     * @date    2023-04-04 16:11
     * **********************************************************************
     * @remarks
     ************************************************************************/
    friend std::ostream& operator<<(std::ostream& output, const Version& ver)
    {
        output << "Version : " << ver._version << "\n";
        return output;
    }

protected:
    bool formatVersion();

    void reset();

private:
    FormatType _type{FormatType::MAJ_MIN};
    int32_t _major{0};
    int32_t _minor{0};
    int32_t _patch{0};
    int32_t _build{0};

    std::string _version;
};
}  // namespace yy
