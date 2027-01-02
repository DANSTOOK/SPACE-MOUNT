// Space Mount - Systems/Combat

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HealthComponent.generated.h"

class UDamageType;

/**
 * Cambio de vida. Delta es negativo al recibir dano y positivo al curar, para
 * que la UI pueda animar en un sentido o en otro sin restar por su cuenta.
 * DamageType puede ser nulo: una curacion no tiene tipo de dano.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnHealthChanged,
	float, NewHealth, float, MaxHealth, float, Delta, const UDamageType*, DamageType);

/** El duenyo ha llegado a 0. Killer puede ser nulo (caida, vacio, veneno). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDeath, AActor*, Killer);

/**
 * La vida de cualquier cosa que pueda morir: el jugador, un enemigo, una
 * puerta que se puede reventar.
 *
 * Por que un componente y no una variable en el personaje: el dano tiene que
 * pasar SIEMPRE por aqui (regla del proyecto). Si la vida vive en el peon,
 * cada actor nuevo que pueda morir se reescribe entera, y el dia que migremos
 * a GAS habria que buscar todos los sitios que tocan la vida a mano.
 *
 * Se engancha solo a OnTakeAnyDamage del duenyo, asi que un actor no necesita
 * sobrescribir TakeDamage ni saber que existe este componente: basta con
 * anyadirlo. El dano radial y el de punto del motor tambien pasan por ahi.
 *
 * Sin Tick: la vida solo cambia cuando algo la cambia.
 */
UCLASS(ClassGroup = (SpaceMount), meta = (BlueprintSpawnableComponent, DisplayName = "Health Component"))
class SPACEMOUNT_API UHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHealthComponent();

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Vida")
	FOnHealthChanged OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Vida")
	FOnDeath OnDeath;

	UFUNCTION(BlueprintPure, Category = "Space Mount|Vida")
	float GetHealth() const { return CurrentHealth; }

	UFUNCTION(BlueprintPure, Category = "Space Mount|Vida")
	float GetMaxHealth() const { return MaxHealth; }

	/**
	 * Cambia la vida maxima, para los datos de rango. Antes de BeginPlay el
	 * duenyo nace con ella llena; despues solo recorta la vida que ya tenga.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Vida")
	void SetMaxHealth(float NewMaxHealth);

	/**
	 * Cuanto multiplica el danyo un impacto en ese hueso.
	 *
	 * Si el hueso no esta en la tabla se sube por el esqueleto hasta encontrar
	 * un antepasado que si este; si no hay ninguno, devuelve 1. Un hueso vacio
	 * —un trazo contra la capsula, que no tiene hueso— tambien da 1.
	 */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Vida|Zonas")
	float GetZoneMultiplier(FName Bone) const;

	/** Si ese impacto cuenta como critico, para el aviso de la UI. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Vida|Zonas")
	bool IsCriticalZone(FName Bone) const { return GetZoneMultiplier(Bone) >= CriticalThreshold; }

	/**
	 * La zona que corresponde a un disparo: el hueso que pasa mas cerca de la
	 * linea entre el canyon y el impacto. Se mide contra la LINEA y no contra
	 * el punto de impacto porque el physics asset del import tiene dos
	 * capsulas gigantes y el impacto cae sobre ellas, no sobre el cuerpo.
	 */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Vida|Zonas")
	float GetZoneMultiplierForShot(const FVector& Desde, const FVector& Hasta) const;

	/** Que hueso decide la zona de un disparo. Esta para poder comprobarlo. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Vida|Zonas")
	FName GetZoneBoneForShot(const FVector& Desde, const FVector& Hasta) const;

	/** 0..1, lista para enchufar a una ProgressBar sin dividir en el widget. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Vida")
	float GetHealthPercent() const;

	UFUNCTION(BlueprintPure, Category = "Space Mount|Vida")
	bool IsDead() const { return bIsDead; }

	/**
	 * Cura una cantidad fija. Devuelve lo que ha curado de verdad, que no es lo
	 * mismo que lo pedido si ya estaba casi llena: el que llama lo necesita para
	 * decidir si gasta el objeto o no.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Vida")
	float Heal(float Amount);

	/**
	 * Cura una fraccion de la vida MAXIMA, no de la que falta.
	 *
	 * Asi "medio botiquin" significa siempre 50 puntos y no "la mitad de lo que
	 * te queda", que con 10 de vida curaria 5 y no se notaria. 1.0 deja la vida
	 * llena desde donde sea.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Vida")
	float HealByFraction(float Fraction);

	/**
	 * Mata sin pasar por el sistema de dano. Para scripts y para depurar.
	 * No lo llames desde combate: ahi el camino es ApplyDamage.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Vida")
	void Kill(AActor* Killer);

	/** Devuelve la vida al maximo y resucita. Para el respawn del sandbox. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Vida")
	void ResetHealth();

	/**
	 * Fija la vida a un valor concreto, para cargar una partida.
	 *
	 * No pasa por el sistema de danyo a proposito: cargar con 37 de vida no es
	 * recibir 63 de danyo, y hacerlo asi dispararia OnDamaged, el hitmarker y
	 * hasta la muerte si el guardado fuera de 0.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Vida")
	void RestoreHealth(float NewHealth);

	/**
	 * Ignora todo el danyo durante unos segundos.
	 *
	 * Existe por la reaparicion: el jugador vuelve al PlayerStart y los
	 * enemigos que lo mataron siguen a siete metros y apuntando, asi que sin
	 * esto la vuelta es morir otra vez. Medido en PIE, tres enemigos bajan al
	 * jugador de 100 a 0 en 21 segundos estando quieto.
	 *
	 * Va aqui y no en el controlador porque este es el unico sitio por el que
	 * pasa el danyo: una inmunidad escrita fuera se la saltaria cualquier
	 * fuente nueva. No usa Tick: es una marca de tiempo que se compara.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Vida")
	void SetInvulnerableFor(float Seconds);

	UFUNCTION(BlueprintPure, Category = "Space Mount|Vida")
	bool IsInvulnerable() const;

protected:
	virtual void BeginPlay() override;

	/** Pone la raiz y la malla a bloquear el canal de visibilidad. */
	void HacerAlcanzable(AActor* Duenyo);

	/** Hook de presentacion: sangre, sonido, sacudida de camara. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Space Mount|Vida", meta = (DisplayName = "On Damaged"))
	void BP_OnDamaged(float Damage, const UDamageType* DamageType, AActor* Causer);

	UFUNCTION(BlueprintImplementableEvent, Category = "Space Mount|Vida", meta = (DisplayName = "On Died"))
	void BP_OnDied(AActor* Killer);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Vida", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float MaxHealth = 100.0f;

	/**
	 * Lo que multiplica el danyo segun por donde entre el disparo.
	 *
	 * Vive en la VICTIMA y no en el arma: una cabeza es una cabeza dispare
	 * quien dispare, y asi el jugador y el enemigo comparten la misma tabla
	 * sin que nadie la escriba dos veces. Un bicho acorazado por delante se
	 * resuelve cambiandole el mapa, no tocando las armas.
	 *
	 * La clave es el nombre del hueso. No hace falta listar los 27: el hueso
	 * que no este se hereda de su PADRE, asi que "hand_r" cubre tambien los
	 * dedos, y lo que no tenga ningun antepasado en la tabla se queda en 1.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Vida|Zonas")
	TMap<FName, float> ZoneMultipliers;

	/**
	 * A partir de que multiplicador el impacto cuenta como critico. Es solo
	 * para el aviso de la UI: el danyo lo decide el multiplicador, no esto.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Vida|Zonas", meta = (ClampMin = "1.0"))
	float CriticalThreshold = 1.5f;

	/**
	 * Al arrancar, deja al duenyo alcanzable por los trazos de las armas.
	 *
	 * Lo hace el componente de vida y no cada clase porque es la misma regla
	 * para todos: lo que se puede matar tiene que poder recibir un disparo. El
	 * perfil Pawn de serie IGNORA el canal de visibilidad —es lo que evita que
	 * la camara choque contigo—, asi que sin esto el jugador era invulnerable
	 * al laser enemigo y no habia ni un aviso que lo dijera.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Vida")
	bool bMakeOwnerHittable = true;

	/**
	 * Vida al empezar. -1 significa "llena", que es lo normal; se deja abierto
	 * para colocar en el mapa un enemigo ya herido sin tocar su clase.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Vida")
	float StartingHealth = -1.0f;

	/**
	 * Si el duenyo deja de estorbar al morir. Un enemigo tirado en el suelo
	 * sigue bloqueando los disparos y los pasos si no se apaga su colision.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Vida")
	bool bDisableCollisionOnDeath = true;

private:
	UFUNCTION()
	void HandleAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType,
		AController* InstigatedBy, AActor* DamageCauser);

	/** Un solo sitio donde cambia la vida: asi el aviso no se puede olvidar. */
	void SetHealth(float NewHealth, float Delta, const UDamageType* DamageType, AActor* Causer);

	void HandleDeath(AActor* Killer);

	UPROPERTY(VisibleInstanceOnly, Category = "Space Mount|Vida")
	float CurrentHealth = 100.0f;

	UPROPERTY(VisibleInstanceOnly, Category = "Space Mount|Vida")
	bool bIsDead = false;

	/** Instante de mundo hasta el que no se recibe danyo. Negativo = nunca. */
	UPROPERTY(VisibleInstanceOnly, Category = "Space Mount|Vida")
	float InvulnerableUntil = -1.0f;
};
