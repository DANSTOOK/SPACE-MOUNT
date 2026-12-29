// Space Mount - GameMode base: aplica el perfil fisico del cuerpo celeste del nivel.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SpaceMountGameModeBase.generated.h"

class UCelestialBodyDataAsset;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCelestialBodyApplied, UCelestialBodyDataAsset*, Body);

/**
 * Cada nivel declara en que cuerpo celeste ocurre. El GameMode traduce ese dato
 * a la gravedad del mundo y a los parametros de movimiento de los peones.
 *
 * Por que aqui y no en el nivel: si la gravedad vive suelta en WorldSettings,
 * cada mapa la repite a mano y nadie puede consultarla en tiempo de ejecucion.
 * Centralizada, el jetpack, la caida de objetos y la UI leen el mismo valor.
 */
UCLASS(Abstract, meta = (DisplayName = "Space Mount Game Mode Base"))
class SPACEMOUNT_API ASpaceMountGameModeBase : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASpaceMountGameModeBase();

	/** La UI y los sistemas escuchan; nadie sondea la gravedad en bucle. */
	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Entorno|Events")
	FOnCelestialBodyApplied OnCelestialBodyApplied;

	UFUNCTION(BlueprintPure, Category = "Space Mount|Entorno")
	UCelestialBodyDataAsset* GetCelestialBody() const;

	/** Gravedad efectiva en m/s^2. 9.81 si el nivel no declara cuerpo. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Entorno")
	float GetSurfaceGravity() const;

	/** Aplica al peon el salto, control aereo y frenado del cuerpo actual. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Entorno")
	void ApplyCelestialBodyToPawn(APawn* Pawn) const;

protected:
	/** Cuerpo celeste de este nivel. Vacio = gravedad terrestre. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Entorno")
	TObjectPtr<UCelestialBodyDataAsset> CelestialBody;

	//~ Begin AActor / AGameModeBase Interface
	virtual void BeginPlay() override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	//~ End Interface

private:
	/** Escribe la gravedad en WorldSettings. Se hace una vez, al arrancar. */
	void ApplyWorldGravity() const;
};
