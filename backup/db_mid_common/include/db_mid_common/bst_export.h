#pragma once

#if defined(_MSC_VER)
#    define BST_DECL_EXPORT __declspec(dllexport)
#    define BST_DECL_IMPORT __declspec(dllimport)
#elif defined(__ARMCC__) || defined(__CC_ARM)
#    if defined(ANDROID) || defined(__linux__) || defined(__linux)
#        define BST_DECL_EXPORT __attribute__((visibility("default")))
#        define BST_DECL_IMPORT __attribute__((visibility("default")))
#    else
#        define BST_DECL_EXPORT __declspec(dllexport)
#        define BST_DECL_IMPORT __declspec(dllimport)
#    endif
#elif defined(__GNUC__)
#    if defined(WIN32) || defined(_WIN32) || defined(__WIN32__) || \
        defined(__NT__) || defined(WIN64) || defined(_WIN64) ||    \
        defined(__WIN64__)
#        define BST_DECL_EXPORT __declspec(dllexport)
#        define BST_DECL_IMPORT __declspec(dllimport)
#    else
#        define BST_DECL_EXPORT __attribute__((visibility("default")))
#        define BST_DECL_IMPORT __attribute__((visibility("default")))
#    endif
#else
#    define BST_DECL_EXPORT __attribute__((visibility("default")))
#    define BST_DECL_IMPORT __attribute__((visibility("default")))
#endif

#ifndef BST_API
#    if defined(BST_MID_COMMON_LIBRARY)
#        define BST_API BST_DECL_EXPORT
#    else
#        define BST_API BST_DECL_IMPORT
#    endif
#endif /*BST_API*/
