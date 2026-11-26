#pragma once

#include "CoreMinimal.h"
#include "ArmorModPreviewActor.h"
#include "WeaponModPreviewActor.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;
class ULineBatchComponent;
class UWeaponBaseItemData;
class UWpnModBaseItemData;

USTRUCT()
struct FWeaponSocketMarkerEntry
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Sphere = nullptr;

	UPROPERTY()
	TObjectPtr<UTextRenderComponent> Label = nullptr;

	UPROPERTY()
	FName SocketName = NAME_None;

	float HitRadius = 6.f;
};

/**
 * Превью модификации оружия: без сетки (ModGrids пустые — базовый Tick не рисует линии).
 * Маркеры — сферы у сокетов меша + подписи имён.
 */
UCLASS()
class BACKTOZARAYSK_API AWeaponModPreviewActor : public AArmorModPreviewActor
{
	GENERATED_BODY()

public:
	AWeaponModPreviewActor();

	/** Сокеты из этого списка не получают маркеров (окно модификации оружия). */
	void SetModSocketsHiddenFromWeaponModWindow(const TArray<FName>& HiddenSocketNames);

	/** Показать меши установленных модов оружия на превью. */
	void SetInstalledWeaponMods(UWeaponBaseItemData* WeaponItemData);

	/** Пересобрать маркеры после SetMeshFromEquipped. */
	void RebuildSocketMarkers();

	void SetHoveredSocketIndex(int32 Index);

	/** Подсветка сокета при DnD мода оружия: зелёный — можно установить, красный — нельзя. */
	void SetWeaponSocketDragFeedback(UWeaponBaseItemData* WeaponItem, UWpnModBaseItemData* DraggedMod, int32 SocketMarkerIndex);
	void ClearWeaponSocketDragFeedback();

	/** Хит-тест по лучу камеры превью; OutSocketIndex — индекс в списке маркеров. */
	bool HitTestSocketFromWidgetPosition(FVector2D LocalPosInWidget, FVector2D WidgetSize, int32& OutSocketIndex) const;

	int32 GetHoveredSocketIndex() const { return HoveredSocketIndex; }
	FName GetSocketNameByIndex(int32 Index) const;

protected:
	virtual void Tick(float DeltaTime) override;

	UPROPERTY()
	TArray<FWeaponSocketMarkerEntry> SocketMarkers;

	int32 HoveredSocketIndex = INDEX_NONE;

	TWeakObjectPtr<UWeaponBaseItemData> DragFeedbackWeapon;
	TWeakObjectPtr<UWpnModBaseItemData> DragFeedbackMod;
	int32 DragFeedbackSocketIndex = INDEX_NONE;

	TArray<FName> ModSocketsHiddenFromModWindow;

	/** Линии от подписи к сокету (отдельно от сетки брони). */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<ULineBatchComponent> SocketLinkLineBatch = nullptr;

	static bool RayIntersectSphere(FVector RayOrigin, FVector RayDir, FVector Center, float Radius, float& OutT);

	void ClearSocketMarkers();
	void AddMarkerForSocketName(USceneComponent* AttachParent, FName SocketName);
	void UpdateSocketMarkerVisuals();
};
