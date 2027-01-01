// Space Mount - Systems/Combat

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EquipComponent.generated.h"

class AWeaponBase;
class UInventoryComponent;
class UItemDataAsset;

/** Ha cambiado lo que se lleva en la mano. Item nulo = manos libres. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEquippedChanged, UItemDataAsset*, Item, bool, bDesenfundada);

/** Se ha usado un objeto y ha hecho algo. Efecto = cuanta vida ha devuelto. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnItemUsed, UItemDataAsset*, Item, float, Efecto);

/**
 * El arma ha dado en algo con vida. Lo reemite el componente y no el arma
 * porque el arma se genera y se destruye al cambiar de ranura: la UI no puede
 * suscribirse a algo que desaparece. El componente vive lo que vive el peon.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnHitConfirmed, AActor*, Blanco, bool, bMortal, float, MultiplicadorZona);

/** El calor del arma que llevas, reemitido por la misma razon que el acierto. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnWeaponHeatChanged, int32, Disparos, int32, Tope, bool, bSobrecalentada);

/**
 * Lo que Matteo lleva en la mano.
 *
 * La barra rapida ya decia que objeto estaba elegido, pero no se veia: esto
 * cierra ese hueco. Escucha OnHotbarSelectionChanged y monta o desmonta el
 * actor del objeto en el esqueleto, sin que el personaje tenga que saber nada
 * de armas.
 *
 * Desenfundar y enfundar es lo que significa equipar: el arma en la mano
 * dispara, el arma en la cadera no. Pasar a una ranura vacia la enfunda, no la
 * hace desaparecer, porque sigue estando en la mochila.
 *
 * Que actor se genera sale del propio item (EquipActorClass), asi que esto vale
 * igual para una linterna o un escaner sin tocar una linea.
 */
UCLASS(ClassGroup = (SpaceMount), meta = (BlueprintSpawnableComponent, DisplayName = "Equip Component"))
class SPACEMOUNT_API UEquipComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEquipComponent();

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Equipo")
	FOnEquippedChanged OnEquippedChanged;

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Equipo")
	FOnHitConfirmed OnHitConfirmed;

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Equipo")
	FOnWeaponHeatChanged OnWeaponHeatChanged;

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Equipo")
	FOnItemUsed OnItemUsed;

	/** Dispara lo que haya en la mano. False si no hay arma o esta enfundada. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Equipo")
	bool FireEquipped();

	/**
	 * Usa lo que esta elegido en la barra rapida: de momento, curar.
	 *
	 * Esto vive aqui y no en el inventario porque el inventario no tiene por
	 * que saber que existe la vida. Aqui ya estan los dos lados a mano.
	 *
	 * No gasta el objeto si no ha servido de nada: con la vida llena, el
	 * botiquin sigue en la mochila.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Equipo")
	bool UseSelectedItem();

	UFUNCTION(BlueprintPure, Category = "Space Mount|Equipo")
	bool IsDrawn() const { return bDrawn; }

	/**
	 * Que pose de guardia toca, como entero, para el BlendPosesByInt del
	 * AnimBP. Sin arma devuelve 0, que es la de pistola: un valor fuera de
	 * rango en ese nodo deja al personaje en pose de reposo sin avisar.
	 */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Equipo")
	int32 GetGripPoseIndex() const;

	UFUNCTION(BlueprintPure, Category = "Space Mount|Equipo")
	UItemDataAsset* GetEquippedItem() const { return EquippedItem; }

	UFUNCTION(BlueprintPure, Category = "Space Mount|Equipo")
	AWeaponBase* GetEquippedWeapon() const { return EquippedWeapon; }

	/**
	 * Saca el arma a la mano. La llama el input de apuntar, no la barra rapida.
	 *
	 * Elegir la ranura ya no desenfunda: el personaje andaba con el blaster en
	 * la mano sin venir a cuento y el montaje saltaba al cambiar de ranura.
	 * Ahora elegir deja el arma colgada de la cadera y solo apuntar la saca.
	 *
	 * Devuelve false si no hay nada que sacar o ya estaba fuera, para que quien
	 * llame sepa si de verdad ha pasado algo.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Equipo")
	bool TryDraw();

	/** La guarda en la cadera. False si no habia nada fuera. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Equipo")
	bool TryHolster();

	/** Hay algo empunyable elegido, este fuera o en la cadera. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Equipo")
	bool HasEquippable() const { return EquippedActor != nullptr; }

	/** Vuelve a mirar la barra rapida. La llama el Blueprint tras un respawn. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Equipo")
	void RefreshFromHotbar();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Space Mount|Equipo", meta = (DisplayName = "On Drawn"))
	void BP_OnDrawn(UItemDataAsset* Item);

	UFUNCTION(BlueprintImplementableEvent, Category = "Space Mount|Equipo", meta = (DisplayName = "On Holstered"))
	void BP_OnHolstered(UItemDataAsset* Item);

	/** Hueso o socket de la mano derecha donde va lo empunyado. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Equipo")
	FName HandSocketName = TEXT("HandSocket");

	/** Donde se cuelga lo enfundado. La cadera. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Equipo")
	FName HolsterSocketName = TEXT("HolsterSocket");

private:
	UFUNCTION()
	void HandleHotbarChanged(int32 SlotIndex, UItemDataAsset* Item);

	UFUNCTION()
	void HandleInventoryUpdated();

	/** Genera el actor del item y lo cuelga de la cadera. No desenfunda. */
	void Prepare(UItemDataAsset* Item);

	/** Lo pasa a la mano, con el agarre del arma aplicado. */
	void Draw();

	/** A la cadera: sigue siendo tuyo, pero no dispara. */
	/** Reenvia el acierto del arma de turno como propio. */
	UFUNCTION()
	void HandleTargetHit(AActor* Blanco, bool bMortal, float MultiplicadorZona);

	UFUNCTION()
	void HandleHeatChanged(int32 Disparos, int32 Tope, bool bSobrecalentada);

	void Holster();

	/**
	 * Le dice a la camara que encuadre pide el arma que hay en la mano.
	 *
	 * Busca UAimCameraComponent por clase en el mismo actor, que es el
	 * desacoplamiento de siempre del proyecto: no castea al personaje, asi que
	 * un peon sin camara de apuntado simplemente no tiene nada que cambiar.
	 */
	void AplicarEncuadreDeArma();

	/** Fuera del mundo: ya no esta en la mochila. */
	void DestroyEquipped();

	/** El esqueleto al que se engancha. Nulo si el duenyo no tiene malla. */
	USceneComponent* GetAttachParent() const;

	UPROPERTY()
	TObjectPtr<UInventoryComponent> Inventory;

	UPROPERTY()
	TObjectPtr<UItemDataAsset> EquippedItem;

	UPROPERTY()
	TObjectPtr<AActor> EquippedActor;

	/** El mismo actor, ya casteado, cuando ademas es un arma. */
	UPROPERTY()
	TObjectPtr<AWeaponBase> EquippedWeapon;

	bool bDrawn = false;
};
