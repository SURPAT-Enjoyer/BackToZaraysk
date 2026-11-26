// Minimal private-member access helpers (same pattern as NetcodeUnitTest NUTUtil.h macros).
// Kept local so TonemapOverride does not depend on the NetcodeUnitTest module (breaks packaged builds).

#pragma once

template<typename Accessor, typename Accessor::Member Member>
struct AccessPrivate
{
	friend typename Accessor::Member GetPrivate(Accessor InAccessor)
	{
		return Member;
	}
};

#define IMPLEMENT_GET_PRIVATE_VAR(InClass, VarName, VarType) \
	struct InClass##VarName##Accessor \
	{ \
		using Member = VarType InClass::*; \
		friend Member GetPrivate(InClass##VarName##Accessor); \
	}; \
	template struct AccessPrivate<InClass##VarName##Accessor, &InClass::VarName>;

#define GET_PRIVATE(InClass, InObj, MemberName) (*InObj).*GetPrivate(InClass##MemberName##Accessor())

#define GET_PRIVATE_REF(InClass, InObj, MemberName) GET_PRIVATE(InClass, InObj, MemberName)
