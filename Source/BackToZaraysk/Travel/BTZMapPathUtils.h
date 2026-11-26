#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/SoftObjectPtr.h"

namespace BTZMapPathUtils
{
	inline FString NormalizeMapPackagePath(const FString& MapPath)
	{
		FString Normalized = MapPath;
		Normalized.TrimStartAndEndInline();
		if (Normalized.IsEmpty())
		{
			return Normalized;
		}

		if (Normalized.Contains(TEXT(".")))
		{
			const FString PackagePath = FPackageName::ObjectPathToPackageName(Normalized);
			if (!PackagePath.IsEmpty())
			{
				Normalized = PackagePath;
			}
		}

		return Normalized;
	}

	inline FString SoftWorldToPackagePath(const TSoftObjectPtr<UWorld>& Map)
	{
		if (Map.IsNull())
		{
			return FString();
		}

		const FSoftObjectPath SoftPath = Map.ToSoftObjectPath();
		const FString PackageName = SoftPath.GetLongPackageName();
		if (!PackageName.IsEmpty())
		{
			return PackageName;
		}

		return NormalizeMapPackagePath(SoftPath.ToString());
	}

	inline FString SoftWorldToPackagePath(const FSoftObjectPath& SoftPath)
	{
		if (!SoftPath.IsValid())
		{
			return FString();
		}

		const FString PackageName = SoftPath.GetLongPackageName();
		if (!PackageName.IsEmpty())
		{
			return PackageName;
		}

		return NormalizeMapPackagePath(SoftPath.ToString());
	}

	inline bool MapPackagePathsMatch(const FString& A, const FString& B)
	{
		const FString Left = NormalizeMapPackagePath(A);
		const FString Right = NormalizeMapPackagePath(B);
		return !Left.IsEmpty() && Left.Equals(Right, ESearchCase::IgnoreCase);
	}

	inline FName SoftWorldToShortName(const TSoftObjectPtr<UWorld>& Map)
	{
		const FString PackagePath = SoftWorldToPackagePath(Map);
		return PackagePath.IsEmpty() ? NAME_None : FName(*FPackageName::GetShortName(PackagePath));
	}

	inline TSoftObjectPtr<UWorld> MakeSoftWorld(const TCHAR* PackagePath)
	{
		const FString Package = NormalizeMapPackagePath(PackagePath);
		if (Package.IsEmpty())
		{
			return TSoftObjectPtr<UWorld>();
		}

		const FString AssetName = FPackageName::GetShortName(Package);
		return TSoftObjectPtr<UWorld>(FSoftObjectPath(FString::Printf(TEXT("%s.%s"), *Package, *AssetName)));
	}
}
