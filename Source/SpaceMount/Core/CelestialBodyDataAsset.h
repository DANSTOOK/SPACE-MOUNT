// Space Mount - Perfil fisico de un cuerpo celeste (Luna, Marte, Fobos...).
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CelestialBodyDataAsset.generated.h"

#if WITH_EDITOR
class FDataValidationContext;
#endif

/**
 * Datos de un cuerpo celeste. La gravedad se autoriza en m/s^2 porque es como
 * se publica en las fichas reales (Luna 1.62, Marte 3.72, Fobos 0.0057); la
 * conversion a las unidades de Unreal (cm/s^2, negativa) vive aqui y no
 * dispersa por el juego.
 */
UCLASS(BlueprintType, meta = (DisplayName = "Celestial Body Data Asset"))
class SPACEMOUNT_API UCelestialBodyDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Clave canonica: Moon, Mars, Phobos. Igual que ItemID, nunca una ruta de asset. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identidad", meta = (DisplayPriority = "1"))
	FName BodyID;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identidad", meta = (DisplayPriority = "2"))
	FText DisplayName;

	/** Gravedad superficial en m/s^2. Tierra = 9.81. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gravedad", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "30.0"))
	float GravityMetersPerSecondSquared = 9.81f;

	/**
	 * Impulso de salto en cm/s. No se deriva de la gravedad a proposito: con
	 * menos gravedad el mismo impulso ya sube mucho mas, y cada cuerpo necesita
	 * su ajuste de tacto para que el salto no deje de ser jugable.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movimiento", meta = (ClampMin = "0.0"))
	float JumpZVelocity = 700.0f;

	/** Control en el aire (0-1). En vacio sin atmosfera deberia ser bajo. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movimiento", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AirControl = 0.35f;

	/** Frenado horizontal mientras se cae. En vacio, 0: nada te frena. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movimiento", meta = (ClampMin = "0.0"))
	float BrakingDecelerationFalling = 0.0f;

	/** Velocidad de caida maxima en cm/s. 0 = sin limite. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movimiento", meta = (ClampMin = "0.0"))
	float TerminalVelocity = 0.0f;

	/** Gravedad del mundo en las unidades de Unreal: cm/s^2 y negativa. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Gravedad")
	float GetWorldGravityZ() const { return -GravityMetersPerSecondSquared * 100.0f; }

	/** Fraccion de g terrestre. Para la UI y para escalar fuerzas de jetpack. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Gravedad")
	float GetGravityInEarthG() const { return GravityMetersPerSecondSquared / 9.80665f; }

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
