// Space Mount - Systems/Inventory

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/InteractableInterface.h"
#include "Systems/Inventory/ItemTypes.h"
#include "StorageContainerBase.generated.h"

class UInventoryComponent;
class UStaticMeshComponent;
class USphereComponent;

/**
 * Cofre, caja o taquilla: un actor con su propio inventario, del que el jugador
 * saca cosas. Abstracta a proposito; BP_Container_* aporta malla, animacion de
 * apertura y sonido.
 *
 * El contenedor NO abre la UI: emite BP_OnOpened y el Blueprint decide que
 * widget mostrar. Asi el C++ no sabe nada de UMG, igual que el resto del
 * inventario.
 *
 * Como el pickup, se registra solo en el UInteractorComponent del jugador via
 * overlap: nada sondea por fotograma.
 */
UCLASS(Abstract, Blueprintable, meta = (DisplayName = "Storage Container Base"))
class SPACEMOUNT_API AStorageContainerBase : public AActor, public IInteractableInterface
{
	GENERATED_BODY()

public:
	AStorageContainerBase();

	//~ Begin IInteractableInterface
	virtual bool Interact_Implementation(AActor* Interactor) override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual FText GetInteractionPrompt_Implementation() const override;
	virtual bool OpensPanel_Implementation() const override { return true; }
	//~ End IInteractableInterface

	UFUNCTION(BlueprintPure, Category = "Space Mount|Container")
	UInventoryComponent* GetInventory() const { return Inventory; }

	UFUNCTION(BlueprintPure, Category = "Space Mount|Container")
	FText GetContainerName() const { return ContainerName; }

	/** True si ya no queda nada dentro. La UI lo usa para cerrar o atenuar. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Container")
	bool IsEmpty() const;

	/**
	 * Pasa una casilla del cofre al inventario de Taker. Lo llama la UI al hacer
	 * clic en una casilla del cofre. Amount < 0 = la pila entera.
	 * @return unidades realmente cogidas.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Container")
	int32 TakeSlot(AActor* Taker, int32 SlotIndex, int32 Amount = -1);

	/** El boton "Coger todo": vacia el cofre en el inventario hasta donde quepa. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Container")
	int32 TakeAll(AActor* Taker);

	/** Guardar: del inventario del jugador al cofre. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Container")
	int32 StoreSlot(AActor* Storer, int32 SlotIndex, int32 Amount = -1);

	/** Lo llama la UI al cerrar el panel, para que el cofre pueda animarse. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Container")
	void CloseContainer(AActor* Interactor);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Hook de presentacion: abrir la tapa, el sonido, y mostrar el widget. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Space Mount|Container", meta = (DisplayName = "On Opened"))
	void BP_OnOpened(AActor* Interactor);

	UFUNCTION(BlueprintImplementableEvent, Category = "Space Mount|Container", meta = (DisplayName = "On Closed"))
	void BP_OnClosed(AActor* Interactor);

	/** Se dispara cuando el cofre se queda vacio. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Space Mount|Container", meta = (DisplayName = "On Emptied"))
	void BP_OnEmptied();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> InteractionSphere;

	/** El inventario del cofre. Sus casillas se configuran en el Blueprint hijo. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInventoryComponent> Inventory;

	/** Lo que lee el aviso: "Abrir taquilla de la base Krahe". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Container")
	FText ContainerName;

	/**
	 * Tabla de loot. Se tira una vez en BeginPlay: cada linea pasa su Chance y,
	 * si sale, mete una cantidad entre Min y Max. Dejarla vacia y rellenar
	 * StartingItems del componente tambien vale, para un cofre de contenido fijo.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Container")
	TArray<FContainerLootEntry> LootTable;

	/** Semilla fija para que un cofre concreto de siempre lo mismo. 0 = aleatorio. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Container")
	int32 LootSeed = 0;

	/**
	 * Un cofre vacio deja de ofrecer interaccion.
	 *
	 * Por defecto NO: un cofre tambien sirve para guardar, asi que vaciarlo no
	 * puede dejarlo cerrado para siempre. Esto es para montones de botin de un
	 * solo uso, que si conviene que dejen de ofrecerse al recogerlos.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Container")
	bool bHideWhenEmpty = false;

private:
	/** Reparte LootTable en el inventario del cofre. */
	void RollLoot();

	/** Saca el UInventoryComponent de un actor, o nullptr. */
	static UInventoryComponent* GetInventoryOf(AActor* Actor);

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
