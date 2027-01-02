// Space Mount - Systems/Combat

#include "Systems/Combat/EnemyRankDataAsset.h"

#include "GameFramework/DamageType.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "SpaceMountEnemyRank"

FPrimaryAssetId UEnemyRankDataAsset::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("EnemyRank"), GetFName());
}

#if WITH_EDITOR
EDataValidationResult UEnemyRankDataAsset::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (BaseHealth <= 0.0f)
	{
		Context.AddError(LOCTEXT("NoHealth", "BaseHealth debe ser mayor que 0: el enemigo naceria muerto."));
		Result = EDataValidationResult::Invalid;
	}

	if (LoseSightRadius <= SightRadius)
	{
		Context.AddError(LOCTEXT("BadSight", "LoseSightRadius debe ser mayor que SightRadius, o el enemigo te ve y te pierde sin parar en el borde."));
		Result = EDataValidationResult::Invalid;
	}

	if (CombatDistance >= SightRadius)
	{
		Context.AddWarning(LOCTEXT("FarCombat", "CombatDistance no cabe dentro de SightRadius: el enemigo no avanzara nunca al verte."));
	}

	if (WeaponActorClass.IsNull())
	{
		Context.AddWarning(LOCTEXT("NoWeapon", "Sin WeaponActorClass: se usara el arma del Blueprint del enemigo."));
	}

	if (DisplayName.IsEmpty())
	{
		Context.AddWarning(LOCTEXT("NoDisplayName", "DisplayName esta vacio: la UI no tendra nombre que mostrar."));
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
