// Space Mount - Systems/Inventory

#include "Systems/Inventory/ItemDataAsset.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "SpaceMountItem"

FPrimaryAssetId UItemDataAsset::GetPrimaryAssetId() const
{
	// Registra el asset por ItemID para poder resolverlo desde recetas y misiones.
	return FPrimaryAssetId(TEXT("Item"), ItemID.IsNone() ? GetFName() : ItemID);
}

#if WITH_EDITOR
EDataValidationResult UItemDataAsset::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (ItemID.IsNone())
	{
		Context.AddError(LOCTEXT("MissingItemID", "ItemID esta vacio. El crafteo y las misiones no podran referenciar este item."));
		Result = EDataValidationResult::Invalid;
	}

	if (DisplayName.IsEmpty())
	{
		Context.AddWarning(LOCTEXT("MissingDisplayName", "DisplayName esta vacio: la UI mostrara la casilla sin nombre."));
	}

	if (MaxStack < 1)
	{
		Context.AddError(LOCTEXT("BadMaxStack", "MaxStack debe ser 1 o mayor."));
		Result = EDataValidationResult::Invalid;
	}

	if (ItemType == EItemType::Weapon && MaxStack > 1)
	{
		Context.AddWarning(LOCTEXT("StackableWeapon", "Un arma apilable es casi siempre un error de datos: usa MaxStack = 1."));
	}

	if (bUnique && MaxStack > 1)
	{
		Context.AddWarning(LOCTEXT("UniqueStackable", "Un objeto unico solo admite una unidad en toda la mochila: MaxStack deberia ser 1."));
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
