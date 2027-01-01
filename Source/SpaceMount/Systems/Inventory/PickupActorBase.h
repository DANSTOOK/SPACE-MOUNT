// Space Mount - Systems/Inventory

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/InteractableInterface.h"
#include "PickupActorBase.generated.h"

class UItemDataAsset;
class UStaticMeshComponent;
class USphereComponent;

/**
 * Base de cualquier item tirado en el mundo. Abstracta a proposito:
 * BP_Pickup_Base hereda de aqui y aporta malla, VFX y audio.
 *
 * La esfera de deteccion se registra sola en el UInteractorComponent del jugador
 * via overlap, de modo que no hay busquedas por frame en ningun lado.
 */
UCLASS(Abstract, Blueprintable, meta = (DisplayName = "Pickup Actor Base"))
class SPACEMOUNT_API APickupActorBase : public AActor, public IInteractableInterface
{
	GENERATED_BODY()

public:
	APickupActorBase();

	//~ Begin IInteractableInterface
	virtual bool Interact_Implementation(AActor* Interactor) override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual FText GetInteractionPrompt_Implementation() const override;
	//~ End IInteractableInterface

	UFUNCTION(BlueprintPure, Category = "Space Mount|Pickup")
	UItemDataAsset* GetItemData() const { return ItemData; }

	UFUNCTION(BlueprintPure, Category = "Space Mount|Pickup")
	int32 GetQuantity() const { return Quantity; }

	/** Reconfigura el pickup en runtime (al soltar items del inventario, por ejemplo). */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Pickup")
	void InitializePickup(UItemDataAsset* InItemData, int32 InQuantity);

protected:
	virtual void BeginPlay() override;

	/**
	 * Tambien en el EDITOR, no solo al arrancar la partida.
	 *
	 * ApplyItemVisuals corria en BeginPlay, que en el editor no corre nunca,
	 * asi que los montones colocados en el mapa se veian como el cubo por
	 * defecto y solo se convertian en su prop al dar a Play. Era justo lo que
	 * hacia pensar que los objetos seguian siendo cubos.
	 */
	virtual void OnConstruction(const FTransform& Transformada) override;

	/**
	 * Pone en la malla lo que diga el item: su malla y su material.
	 * Se llama al nacer y al inicializar, porque un pickup generado al tirar
	 * algo recibe su item despues del BeginPlay.
	 */
	void ApplyItemVisuals();
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Hook de presentacion: VFX, sonido, animacion de recogida. Implementar en BP. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Space Mount|Pickup", meta = (DisplayName = "On Picked Up"))
	void BP_OnPickedUp(AActor* Interactor, int32 AmountTaken);

	/** Hook de presentacion para cuando solo se recoge parte del stack. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Space Mount|Pickup", meta = (DisplayName = "On Quantity Changed"))
	void BP_OnQuantityChanged(int32 NewQuantity);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	/** Radio de "acercarse". Solo genera overlap, no colisiona fisicamente. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> InteractionSphere;

	/** Que item entrega. Se asigna por instancia en el nivel o en el Blueprint hijo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Pickup", meta = (ExposeOnSpawn = "true"))
	TObjectPtr<UItemDataAsset> ItemData;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Pickup", meta = (ClampMin = "1", UIMin = "1", ExposeOnSpawn = "true"))
	int32 Quantity = 1;

	/** Si el inventario solo acepta parte del stack, deja el resto en el suelo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Pickup")
	bool bAllowPartialPickup = true;

private:
	UFUNCTION()
	void HandleSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleSphereEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	/** Interactores a los que nos hemos anunciado, para darnos de baja al morir. */
	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<AActor>> RegisteredInteractors;
};
