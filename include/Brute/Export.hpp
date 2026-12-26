#pragma once

// Symbol export/import macro for building Brute as a static library (default)
// or as a shared library (DLL / .so) via BRUTE_BUILD_SHARED=ON.
#if defined(BRUTE_STATIC_DEFINE)
    #define BRUTE_API
#elif defined(_WIN32) || defined(__CYGWIN__)
    #if defined(BRUTE_EXPORTS)
        #define BRUTE_API __declspec(dllexport)
    #else
        #define BRUTE_API __declspec(dllimport)
    #endif
#elif defined(__GNUC__) && __GNUC__ >= 4
    #define BRUTE_API __attribute__((visibility("default")))
#else
    #define BRUTE_API
#endif
