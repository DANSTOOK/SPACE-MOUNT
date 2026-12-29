// Space Mount - Core

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InteractorComponent.generated.h"

/** La UI escucha esto para mostrar u ocultar el prompt de "Pulsa E". */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnInteractableChanged, AActor*, NewTarget, const FText&, Prompt);

/**
 * Lado del jugador en el sistema de interaccion. Mantiene la lista de actores
 * interactuables cercanos y resuelve cual es el objetivo activo.
 *
 * El registro lo hacen los propios interactuables desde sus eventos de overlap,
 * asi que este componente no tickea ni hace barridos por el mundo.
 */
UCLASS(ClassGroup = (SpaceMount), meta = (BlueprintSpawnableComponent, DisplayName = "Interactor Component"))
class SPACEMOUNT_API UInteractorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UInteractorComponent();

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Interaction|Events")
	FOnInteractableChanged OnInteractableChanged;

	/** Lo llama el interactuable al entrar en su esfera de deteccion. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Interaction")
	void RegisterInteractable(AActor* Interactable);

	/** Lo llama el interactuable al salir, y tambien antes de destruirse. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Interaction")
	void UnregisterInteractable(AActor* Interactable);

	/** Objetivo activo: el candidato valido mas cercano. nullptr si no hay ninguno. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Interaction")
	AActor* GetBestInteractable() const;

	/** Se enlaza a la accion de input "Interact" (tecla F). */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Interaction")
	bool TryInteract();

protected:
	/**
	 * Coseno minimo entre la vista y el candidato para considerar que lo estas
	 * mirando. 0,75 son unos 41 grados a cada lado del centro de la pantalla.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Interaction", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
	float ViewDotThreshold = 0.75f;

	/**
	 * Por debajo de esta distancia (cm) un candidato cuenta aunque no lo mires:
	 * es el "o cuando estas pegado a el" de Minecraft.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Interaction", meta = (ClampMin = "0.0"))
	float AlwaysReachDistance = 150.0f;

private:
	/** Weak: un pickup puede destruirse mientras sigue en la lista. */
	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<AActor>> Candidates;

	/** Ultimo objetivo notificado, para no emitir eventos redundantes a la UI. */
	UPROPERTY(Transient)
	TWeakObjectPtr<AActor> LastBroadcastTarget;

	void PruneAndBroadcast();
};
