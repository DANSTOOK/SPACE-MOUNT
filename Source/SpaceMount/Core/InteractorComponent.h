// Space Mount - Core

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InteractorComponent.generated.h"

/** La UI escucha esto para mostrar u ocultar el prompt de "Pulsa E". */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnInteractableChanged, AActor*, NewTarget, const FText&, Prompt);

/**
 * El aro de "mantener para abrir" se esta llenando, o se ha soltado.
 *
 * Fraccion va de 0 a 1 y llega varias veces por segundo mientras se mantiene;
 * al soltar o al completarse llega una ultima vez con bManteniendo en falso,
 * para que la UI no tenga que adivinar cuando apagar el aro.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnHoldChanged, bool, bManteniendo, float, Fraccion);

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

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Interaction|Events")
	FOnHoldChanged OnHoldChanged;

	/**
	 * Empieza a mantener sobre el objetivo actual.
	 *
	 * Solo los que abren panel —cofres, banco— piden mantener; un monton del
	 * suelo se coge al pulsar. Es la regla de Fortnite y es la correcta:
	 * mantener medio segundo por cada objeto que recoges seria un castigo,
	 * mientras que abrir un cofre sin querer al pasar por encima si molesta.
	 *
	 * Devuelve true si la interaccion ya se ha resuelto en esta misma llamada,
	 * o sea cuando el objetivo no pedia mantener.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Interaction")
	bool StartHold();

	/** Suelta. Si el aro no habia llegado al final, no pasa nada. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Interaction")
	void CancelHold();

	UFUNCTION(BlueprintPure, Category = "Space Mount|Interaction")
	bool IsHolding() const { return bManteniendo; }

	/** Lo lleno que esta el aro, de 0 a 1. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Interaction")
	float GetHoldProgress() const { return HoldProgress; }

	/**
	 * Lo que cuesta abrir un contenedor manteniendo, en segundos.
	 *
	 * 0 lo apaga y devuelve el comportamiento de pulsar. Medio segundo es lo
	 * que usan los del genero: se nota que es deliberado sin que llegue a
	 * sentirse lento.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Interaction", meta = (ClampMin = "0.0", Units = "Seconds"))
	float HoldSeconds = 0.5f;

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

	/** Un paso del aro. Va por temporizador repetido, no por Tick. */
	UFUNCTION()
	void PasoMantener();

	/** Sobre quien se esta manteniendo: si cambia, el aro se cae. */
	UPROPERTY(Transient)
	TWeakObjectPtr<AActor> ObjetivoMantenido;

	bool bManteniendo = false;

	float HoldProgress = 0.0f;

	/** Cada cuanto avanza el aro. 30 Hz basta para que se vea continuo. */
	static constexpr float PasoMantenerSegundos = 0.033f;

	FTimerHandle RelojMantener;
};
