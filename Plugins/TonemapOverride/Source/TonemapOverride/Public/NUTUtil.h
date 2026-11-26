// Minimal compatibility shim for builds that don't include NetcodeUnitTest's NUTUtil.h.
// TonemapOverride uses helper macros to access a few renderer internals in a single translation unit.
#pragma once

// Expose private/protected members in headers included after this point (TU-local).
#ifndef TONEMAPOVERRIDE_NUTUTIL_SHIM
#define TONEMAPOVERRIDE_NUTUTIL_SHIM 1

// IMPORTANT: Include this header as the very first include in the .cpp before any UE headers.
// The .cpp should `#undef private` / `#undef protected` after including the required headers.
#define private public
#define protected public

// NetcodeUnitTest provides these macros; implement the subset we need.
#ifndef IMPLEMENT_GET_PRIVATE_VAR
#define IMPLEMENT_GET_PRIVATE_VAR(ClassType, MemberName, MemberType)
#endif

#ifndef GET_PRIVATE
#define GET_PRIVATE(ClassType, ObjPtr, MemberName) ((ObjPtr)->MemberName)
#endif

#ifndef GET_PRIVATE_REF
#define GET_PRIVATE_REF(ClassType, ObjPtr, MemberName) ((ObjPtr)->MemberName)
#endif

#endif // TONEMAPOVERRIDE_NUTUTIL_SHIM

