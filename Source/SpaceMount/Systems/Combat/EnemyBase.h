// Space Mount - Systems/Combat

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Systems/Inventory/ItemTypes.h"
#include "Core/CombatPoseInterface.h"
#include "EnemyBase.generated.h"

class UHealthComponent;
class APickupActorBase;
class AWeaponBase;
class UWidgetComponent;
class UEnemyRankDataAsset;

/**
 * Cuanto sabe de ti.
 *
 * No son dos estados sino tres, y el del medio es el que se pidio: el enemigo
 * tiene que DUDAR antes de verte, con su interrogacion encima, para que haya
 * un momento en el que todavia puedes agacharte o apartarte. Con solo «te veo
 * / no te veo» la deteccion es instantanea y no se puede jugar contra ella.
 */
UENUM(BlueprintType)
enum class EEnemyAwareness : uint8
{
	/** Ni te huele. Nada encima de la cabeza. */
	Tranquilo	UMETA(DisplayName = "Tranquilo"),
	/** Algo ha visto: interrogacion llenandose. Todavia no dispara. */
	Sospecha	UMETA(DisplayName = "Sospecha"),
	/** Te ha visto: exclamacion, guardia y fuego. */
	Alerta		UMETA(DisplayName = "Alerta")
};

/** Estado y fraccion 0..1 de lo llena que esta la sospecha. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEnemyAwarenessChanged, EEnemyAwareness, Estado, float, Fraccion);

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
class SPACEMOUNT_API AEnemyBase : public ACharacter, public ICombatPoseInterface
{
	GENERATED_BODY()

public:
	AEnemyBase();

	/**
	 * Cuanto sabe de ti, y lo llena que esta la barra de sospecha.
	 *
	 * La UI se suscribe a esto; no pregunta en bucle. Quien lo escribe es el
	 * AEnemyAIController, que es el unico que mide.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Enemigo|Alerta")
	FOnEnemyAwarenessChanged OnAwarenessChanged;

	UFUNCTION(BlueprintCallable, Category = "Space Mount|Enemigo|Alerta")
	void SetAwareness(EEnemyAwareness NuevoEstado, float Fraccion);

	UFUNCTION(BlueprintPure, Category = "Space Mount|Enemigo|Alerta")
	EEnemyAwareness GetAwareness() const { return Awareness; }

	UFUNCTION(BlueprintPure, Category = "Space Mount|Enemigo|Alerta")
	float GetAwarenessFraction() const { return AwarenessFraction; }

	UFUNCTION(BlueprintPure, Category = "Space Mount|Enemigo")
	UWidgetComponent* GetStatusWidget() const { return StatusWidget; }

	/**
	 * La guardia del enemigo: cierto en cuanto te ha visto de verdad.
	 *
	 * Va por interfaz y no por un cast en el AnimBP porque ese cast no prende
	 * desde el DSL, y era justo por eso que el enemigo no sostenia la pose.
	 */
	virtual bool IsWeaponReady_Implementation() const override;

	UFUNCTION(BlueprintPure, Category = "Space Mount|Enemigo")
	UHealthComponent* GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Space Mount|Enemigo")
	FText GetEnemyName() const { return EnemyName; }

	/** El rango, o nulo si este enemigo se configura a mano en su Blueprint. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Enemigo|Rango")
	UEnemyRankDataAsset* GetRankData() const { return RankData; }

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

	/**
	 * Ha cambiado lo que sabe de ti. El Blueprint decide el gesto: erguirse al
	 * sospechar, el respingo al verte.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Space Mount|Enemigo|Alerta", meta = (DisplayName = "On Awareness Changed"))
	void BP_OnAwarenessChanged(EEnemyAwareness Estado, float Fraccion);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Space Mount|Enemigo")
	TObjectPtr<UHealthComponent> Health;

	/**
	 * La chapa que flota sobre la cabeza: barra de vida e icono de alerta.
	 *
	 * En espacio de PANTALLA, no de mundo. En mundo habria que girarla hacia
	 * la camara cada fotograma y ademas encogeria con la distancia hasta no
	 * leerse; en pantalla el motor ya la mantiene de cara y del mismo tamanyo,
	 * que es lo que se quiere de un indicador.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Space Mount|Enemigo")
	TObjectPtr<UWidgetComponent> StatusWidget;

	/** Altura a la que cuelga sobre el origen del actor. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Enemigo", meta = (Units = "Centimeters"))
	float StatusWidgetHeight = 112.0f;

	/** Mas lejos que esto, la chapa se apaga: a 30 m no se lee y estorba. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Enemigo", meta = (ClampMin = "0.0", Units = "Centimeters"))
	float StatusWidgetMaxDistance = 3500.0f;

	/**
	 * Cada cuanto se comprueba si la chapa debe verse.
	 *
	 * Hace falta un reloj y no bastan los eventos: lo que decide si la chapa
	 * se dibuja donde toca es DONDE esta la camara, y la camara se mueve todo
	 * el rato sin avisar a nadie. Diez veces por segundo sobra, y no es Tick,
	 * que es lo que las reglas del proyecto prohiben para logica.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Space Mount|Enemigo", meta = (ClampMin = "0.0", Units = "Seconds"))
	float StatusWidgetCheckInterval = 0.1f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Space Mount|Enemigo|Alerta")
	EEnemyAwareness Awareness = EEnemyAwareness::Tranquilo;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Space Mount|Enemigo|Alerta", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AwarenessFraction = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Enemigo")
	FText EnemyName;

	/**
	 * El rango de la BRP. Puesto, manda sobre la vida, el arma y los numeros de
	 * IA del Blueprint; vacio, el enemigo se comporta como dicen sus Blueprints.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Enemigo|Rango")
	TObjectPtr<UEnemyRankDataAsset> RankData;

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

	/**
	 * Un enemigo herido ensenya la barra aunque no te haya visto.
	 *
	 * Hace falta porque se puede disparar a uno por la espalda: sin esto la
	 * chapa solo aparece al sospechar, y un enemigo al que acabas de quitar
	 * media vida seguiria sin barra hasta que se diera la vuelta.
	 */
	UFUNCTION()
	void HandleHealthChanged(float NewHealth, float MaxHealth, float Delta, const UDamageType* DamageType);

	/** Decide si la chapa se dibuja. Ver StatusWidgetCheckInterval. */
	void ActualizarChapa();

	FTimerHandle ChapaTimer;

	/** Vuelca RankData sobre la vida, el arma y la IA. Sin rango no hace nada. */
	void AplicarRango();

	/** Tira la tabla y genera un pickup por entrada que salga. */
	void DropLoot();
};
