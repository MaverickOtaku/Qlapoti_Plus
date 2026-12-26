#ifndef SQISIGN_NAMESPACE_H
#define SQISIGN_NAMESPACE_H
#if defined(_WIN32)
#define SQISIGN_API __declspec(dllexport)
#else
#define SQISIGN_API __attribute__((visibility("default")))
#endif
#define SQISIGN_NAMESPACE_GENERIC(s) s
#define SQISIGN_NAMESPACE(s) s
#endif
