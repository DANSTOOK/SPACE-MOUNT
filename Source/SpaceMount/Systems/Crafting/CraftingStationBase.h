// Space Mount - Systems/Crafting

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/InteractableInterface.h"
#include "CraftingStationBase.generated.h"

class UStaticMeshComponent;
class USphereComponent;

/**
 * Banco de trabajo, fabricador, refineria: un sitio donde se craftean recetas
 * que a mano no salen.
 *
 * La estacion NO fabrica nada: fabrica el UCraftingComponent del jugador. Lo
 * unico que aporta la estacion es su StationID, que es lo que una receta exige
 * en RequiredStation. Asi el crafteo funciona igual a mano que en un banco, y
 * no hay dos caminos que puedan divergir.
 *
 * Como el cofre, tampoco abre la UI: emite BP_OnOpened y el Blueprint decide
 * que widget mostrar.
 */
UCLASS(Abstract, Blueprintable, meta = (DisplayName = "Crafting Station Base"))
class SPACEMOUNT_API ACraftingStationBase : public AActor, public IInteractableInterface
{
	GENERATED_BODY()

public:
	ACraftingStationBase();

	//~ Begin IInteractableInterface
	virtual bool Interact_Implementation(AActor* Interactor) override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual FText GetInteractionPrompt_Implementation() const override;
	virtual bool OpensPanel_Implementation() const override { return true; }
	//~ End IInteractableInterface

	/** Lo que una receta pide en RequiredStation. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Crafting")
	FName GetStationID() const { return StationID; }

	UFUNCTION(BlueprintPure, Category = "Space Mount|Crafting")
	FText GetStationName() const { return StationName; }

	/** Lo llama la UI al cerrar el panel, para que la estacion pueda apagarse. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Crafting")
	void CloseStation(AActor* Interactor);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Space Mount|Crafting", meta = (DisplayName = "On Opened"))
	void BP_OnOpened(AActor* Interactor);

	UFUNCTION(BlueprintImplementableEvent, Category = "Space Mount|Crafting", meta = (DisplayName = "On Closed"))
	void BP_OnClosed(AActor* Interactor);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> InteractionSphere;

	/**
	 * El identificador que piden las recetas. EditAnywhere y no EditDefaultsOnly
	 * por la misma razon que NumSlots en los cofres: dos bancos colocados en el
	 * mapa pueden ser de tipos distintos sin crear dos Blueprints.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Crafting")
	FName StationID;

	/** Lo que lee el aviso: "Usar banco de trabajo". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Crafting")
	FText StationName;

private:
	UFUNCTION()
	void HandleSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleSphereEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	/** Para darnos de baja al morir y no dejar un aviso apuntando a un actor muerto. */
	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<AActor>> RegisteredInteractors;
};
