#include "Core/CelestialBodyDataAsset.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "SpaceMountCelestialBody"

FPrimaryAssetId UCelestialBodyDataAsset::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("CelestialBody"), BodyID.IsNone() ? GetFName() : BodyID);
}

#if WITH_EDITOR
EDataValidationResult UCelestialBodyDataAsset::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (BodyID.IsNone())
	{
		Context.AddError(LOCTEXT("NoBodyID", "BodyID esta vacio: es la clave canonica del cuerpo celeste."));
		Result = EDataValidationResult::Invalid;
	}

	if (GravityMetersPerSecondSquared < 0.0f)
	{
		Context.AddError(LOCTEXT("NegativeGravity", "La gravedad se autoriza en magnitud positiva; el signo lo pone GetWorldGravityZ."));
		Result = EDataValidationResult::Invalid;
	}

	if (JumpZVelocity <= 0.0f)
	{
		Context.AddWarning(LOCTEXT("NoJump", "JumpZVelocity es 0: el personaje no podra saltar en este cuerpo."));
	}

	if (DisplayName.IsEmpty())
	{
		Context.AddWarning(LOCTEXT("NoDisplayName", "DisplayName esta vacio: la UI no tendra nombre que mostrar."));
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
