// Space Mount - Core

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "SpaceMountPlayerController.generated.h"

class UHealthComponent;

/** El jugador ha muerto. Lo escucha el HUD para pintar el panel. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPlayerDied, AActor*, Matador);

/** Ha vuelto a la vida y vuelve a tener el mando. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPlayerRespawned);

/**
 * Lleva la muerte y la reaparicion del jugador.
 *
 * Vive en el controlador y no en el peon a proposito: el peon es quien muere,
 * asi que no puede ser quien decida cuando vuelve. El controlador sobrevive a
 * la muerte y es lo unico que sigue ahi para contar los tres segundos.
 */
UCLASS()
class SPACEMOUNT_API ASpaceMountPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ASpaceMountPlayerController();

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Muerte")
	FOnPlayerDied OnPlayerDied;

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Muerte")
	FOnPlayerRespawned OnPlayerRespawned;

	UFUNCTION(BlueprintPure, Category = "Space Mount|Muerte")
	bool IsPlayerDead() const { return bMuerto; }

	/** Segundos tirado en el suelo antes de volver. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Muerte", meta = (ClampMin = "0.0", Units = "Seconds"))
	float RespawnDelay = 3.0f;

	/**
	 * Segundos de inmunidad al volver.
	 *
	 * Los enemigos que te mataron siguen donde estaban, a siete metros y
	 * apuntando al PlayerStart, asi que sin esto reaparecer es morir otra vez
	 * antes de dar un paso. Medido en PIE: tres enemigos bajan al jugador de
	 * 100 a 0 en 21 segundos quieto, y vuelven a engancharlo nada mas volver.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Muerte", meta = (ClampMin = "0.0", Units = "Seconds"))
	float RespawnGrace = 3.0f;

	/**
	 * Si al reaparecer se vacia la mochila.
	 *
	 * Falso de serie: en greybox perder el inventario al morir obliga a
	 * recoger veinte objetos otra vez para volver a probar lo que fallaba.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Muerte")
	bool bLoseInventoryOnDeath = false;

	/** Volver ya, sin esperar al temporizador. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Muerte")
	void Reaparecer();

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	// Instrumentadas para cazar quien deja al controlador sin peon: una muerte
	// dejaba GetPawn() nulo sin pasar por OnUnPossess, que es justo lo que hace
	// SetPawn(null) por su cuenta.
	virtual void SetPawn(APawn* InPawn) override;
	virtual void PawnPendingDestroy(APawn* InPawn) override;

private:
	UFUNCTION()
	void AlMorir(AActor* Matador);

	/** Punto de aparicion mas cercano al que se escogio al empezar. */
	FTransform BuscarSalida() const;

	UPROPERTY()
	TObjectPtr<UHealthComponent> Vida;

	FTimerHandle RelojReaparicion;
	FTimerHandle RelojReposesion;

	/** Red de seguridad: vuelve a poseer si el controlador se quedo sin peon. */
	void ReposeerSiHaceFalta();

	/** El peon que llevaba al reaparecer, para poder volver a el. */
	UPROPERTY()
	TObjectPtr<APawn> UltimoPeon;
	bool bMuerto = false;
};
