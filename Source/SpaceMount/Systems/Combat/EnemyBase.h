// Space Mount - Systems/Combat

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Systems/Inventory/ItemTypes.h"
#include "EnemyBase.generated.h"

class UHealthComponent;
class APickupActorBase;
class AWeaponBase;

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

	UFUNCTION(BlueprintPure, Category = "Space Mount|Enemigo")
	bool IsDead() const;

	/**
	 * A quien le dispara. Lo pone el controlador al verte y lo quita al
	 * perderte. Ya no es inline: avisa a BP_OnTargetChanged, para que la
	 * presentacion —la pose de guardia y el gesto de haberte visto— sea por
	 * evento y no un temporizador preguntando cada cuarto de segundo.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Enemigo|Combate")
	void SetTarget(AActor* Blanco);

	UFUNCTION(BlueprintPure, Category = "Space Mount|Enemigo|Combate")
	AActor* GetTarget() const { return CurrentTarget; }

	/** Un disparo al blanco. False si no hay arma, no hay blanco o esta muerto. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Enemigo|Combate")
	bool FireAtTarget();

	/**
	 * El punto y la direccion desde los que apunta.
	 *
	 * Hay que sobrescribirlo porque la version de serie devuelve la rotacion
	 * del CUERPO, y el controlador solo le sigue el yaw: un jugador mas alto o
	 * mas bajo se salvaria siempre, porque el pitch nunca cambia. Aqui se
	 * apunta al blanco de verdad, en los tres ejes.
	 */
	virtual void GetActorEyesViewPoint(FVector& OutLocation, FRotator& OutRotation) const override;

protected:
	virtual void BeginPlay() override;

	/** Hook de presentacion: ragdoll, explosion, grito. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Space Mount|Enemigo", meta = (DisplayName = "On Died"))
	void BP_OnDied(AActor* Killer);

	/**
	 * Ha soltado un tiro. Para el retroceso; el trazo y el dano ya los lleva el
	 * arma. Solo salta cuando el disparo SALE: si el arma esta caliente o no
	 * hay linea de tiro, no suena.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Space Mount|Enemigo", meta = (DisplayName = "On Fired"))
	void BP_OnFired();

	/**
	 * Ha cambiado a quien mira: un actor al engancharte, nulo al soltarte. El
	 * Blueprint decide con esto si entra o sale de la pose de guardia y si
	 * toca el gesto de haberte visto.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Space Mount|Enemigo", meta = (DisplayName = "On Target Changed"))
	void BP_OnTargetChanged(AActor* Blanco);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Space Mount|Enemigo")
	TObjectPtr<UHealthComponent> Health;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Enemigo")
	FText EnemyName;

	/**
	 * El arma con la que dispara. Es TSubclassOf<AWeaponBase> y no una malla
	 * suelta para que el laser del enemigo pase por el MISMO AWeaponBase que
	 * el del jugador: mismo trazo, mismo tipo de dano, mismo UHealthComponent
	 * al otro lado. Dos caminos de dano acabarian divergiendo.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Enemigo|Combate")
	TSubclassOf<AWeaponBase> WeaponClass;

	/** Hueso o socket del que cuelga. Si no existe, el arma va a la raiz. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Enemigo|Combate")
	FName WeaponSocketName = TEXT("hand_r");

	/** Altura de los ojos sobre el actor, para el origen de su punteria. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Enemigo|Combate", meta = (Units = "Centimeters"))
	float EyeHeight = 70.0f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Space Mount|Enemigo|Combate")
	TObjectPtr<AWeaponBase> Weapon;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Space Mount|Enemigo|Combate")
	TObjectPtr<AActor> CurrentTarget;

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
	 * en el acto.
	 *
	 * Estuvo en 0 mientras no habia animacion de muerte, porque un maniqui de
	 * pie clavado en el sitio no se lee como muerto. Ahora hay tres, y la mas
	 * larga dura 2,75 s: con 0 el enemigo se esfumaba en el fotograma del
	 * disparo y no se veia ninguna. 3,5 s dan tiempo a caer y asentarse.
	 * El botin ya ha salido antes, asi que esto no se lleva nada.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Enemigo", meta = (ClampMin = "0.0", Units = "Seconds"))
	float CorpseLifeSpan = 3.5f;

private:
	UFUNCTION()
	void HandleDeath(AActor* Killer);

	/** Tira la tabla y genera un pickup por entrada que salga. */
	void DropLoot();
};
