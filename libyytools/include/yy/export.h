#pragma once

#if defined(_MSC_VER)
#    define YY_DECL_EXPORT __declspec(dllexport)
#    define YY_DECL_IMPORT __declspec(dllimport)
#elif defined(__ARMCC__) || defined(__CC_ARM)
#    if defined(ANDROID) || defined(__linux__) || defined(__linux)
#        define YY_DECL_EXPORT __attribute__((visibility("default")))
#        define YY_DECL_IMPORT __attribute__((visibility("default")))
#    else
#        define YY_DECL_EXPORT __declspec(dllexport)
#        define YY_DECL_IMPORT __declspec(dllimport)
#    endif
#elif defined(__GNUC__)
#    if defined(WIN32) || defined(_WIN32) || defined(__WIN32__) || \
        defined(__NT__) || defined(WIN64) || defined(_WIN64) ||    \
        defined(__WIN64__)
#        define YY_DECL_EXPORT __declspec(dllexport)
#        define YY_DECL_IMPORT __declspec(dllimport)
#    else
#        define YY_DECL_EXPORT __attribute__((visibility("default")))
#        define YY_DECL_IMPORT __attribute__((visibility("default")))
#    endif
#else
#    define YY_DECL_EXPORT __attribute__((visibility("default")))
#    define YY_DECL_IMPORT __attribute__((visibility("default")))
#endif

#ifndef YY_API
#    if defined(YY_TOOLS_LIBRARY)
#        define YY_API YY_DECL_EXPORT
#    else
#        define YY_API YY_DECL_IMPORT
#    endif
#endif /*YY_API*/
