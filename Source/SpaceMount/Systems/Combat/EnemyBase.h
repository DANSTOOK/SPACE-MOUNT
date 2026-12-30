// Space Mount - Systems/Combat

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Systems/Inventory/ItemTypes.h"
#include "EnemyBase.generated.h"

class UHealthComponent;
class APickupActorBase;

/**
 * Lo que se puede matar y suelta cosas.
 *
 * Abstracta a proposito: BP_Enemy_* pone la malla, el material y mas adelante
 * la IA. De momento no se mueve ni ataca, porque lo que hay que probar es el
 * camino del dano y el botin, no el combate.
 *
 * La vida NO esta aqui: esta en UHealthComponent, igual que la del jugador.
 * Si fuera una variable del enemigo, el dano tendria dos caminos distintos
 * segun a quien le des, y uno de los dos acabaria divergiendo.
 */
UCLASS(Abstract, Blueprintable, meta = (DisplayName = "Enemy Base"))
class SPACEMOUNT_API AEnemyBase : public ACharacter
{
	GENERATED_BODY()

public:
	AEnemyBase();

	UFUNCTION(BlueprintPure, Category = "Space Mount|Enemigo")
	UHealthComponent* GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Space Mount|Enemigo")
	FText GetEnemyName() const { return EnemyName; }

protected:
	virtual void BeginPlay() override;

	/** Hook de presentacion: ragdoll, explosion, grito. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Space Mount|Enemigo", meta = (DisplayName = "On Died"))
	void BP_OnDied(AActor* Killer);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Space Mount|Enemigo")
	TObjectPtr<UHealthComponent> Health;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Enemigo")
	FText EnemyName;

	/**
	 * Lo que suelta al morir. Misma estructura que la de los cofres, a
	 * proposito: un enemigo es un cofre que se defiende, y asi quien ya sabe
	 * rellenar un cofre sabe rellenar un enemigo.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Enemigo|Botin")
	TArray<FContainerLootEntry> LootTable;

	/** Distinto de 0 = este enemigo suelta siempre lo mismo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Enemigo|Botin")
	int32 LootSeed = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Enemigo|Botin")
	TSubclassOf<APickupActorBase> DropPickupClass;

	/** Radio en cm en el que se reparte lo que cae, para que no se amontone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Enemigo|Botin", meta = (ClampMin = "0.0"))
	float DropSpread = 90.0f;

	/**
	 * Segundos que el cuerpo sigue a la vista antes de irse. 0 = desaparece
	 * en el acto, que es lo que se quiere mientras no haya ragdoll ni animacion
	 * de muerte: un maniqui de pie clavado en el sitio no se lee como muerto.
	 * El botin ya ha salido antes, asi que esto no se lleva nada.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Enemigo", meta = (ClampMin = "0.0", Units = "Seconds"))
	float CorpseLifeSpan = 0.0f;

private:
	UFUNCTION()
	void HandleDeath(AActor* Killer);

	/** Tira la tabla y genera un pickup por entrada que salga. */
	void DropLoot();
};
