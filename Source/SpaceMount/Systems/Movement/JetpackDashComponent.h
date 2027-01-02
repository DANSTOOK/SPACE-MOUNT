// Space Mount - Systems/Movement

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "JetpackDashComponent.generated.h"

class ACharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDashed, FVector, Direccion);

/**
 * La esquiva de la mochila propulsada: un impulso lateral en el aire.
 *
 * El personaje lleva un jetpack puesto desde el primer modelo y hasta ahora no
 * hacia nada. Esto es su primer uso: estando en el aire, un empujon corto hacia
 * donde estes moviendote, que en la Luna —con 1,62 m/s2— te deja cruzar una
 * distancia larga antes de caer.
 *
 * Por que un componente y no nodos en el Blueprint del personaje: la regla del
 * proyecto dice que la logica va en componentes, y ademas esto necesita
 * recordar dos cosas entre llamadas (cuando fue el ultimo dash y cuantos
 * llevas sin tocar suelo) que en un grafo acaban como variables sueltas que
 * nadie relaciona.
 *
 * No hay Tick. El enfriado es una marca de tiempo que se compara, y el
 * contador se pone a cero enganchandose al LandedDelegate del Character, que
 * es un evento del motor.
 */
UCLASS(ClassGroup = (SpaceMount), meta = (BlueprintSpawnableComponent, DisplayName = "Jetpack Dash Component"))
class SPACEMOUNT_API UJetpackDashComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UJetpackDashComponent();

	/**
	 * Intenta esquivar hacia donde apunta la entrada de movimiento.
	 *
	 * Devuelve false —y no gasta nada— si estas en el suelo, si el enfriado
	 * sigue corriendo o si ya gastaste los dashes de este salto. Que devuelva
	 * un bool es lo que permite al Blueprint decidir si suena el efecto.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Movimiento")
	bool TryDash();

	UFUNCTION(BlueprintPure, Category = "Space Mount|Movimiento")
	bool CanDash() const;

	/** Cuanto falta para poder volver a esquivar, en segundos. 0 si ya puedes. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Movimiento")
	float GetCooldownRemaining() const;

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Movimiento")
	FOnDashed OnDashed;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Motivo) override;

	/** Empuje lateral, en cm/s. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento")
	float DashImpulse = 1100.0f;

	/**
	 * Empuje hacia arriba que acompana al lateral.
	 *
	 * Sin el, la esquiva se nota como una caida de lado: el personaje ya va
	 * bajando cuando la haces. Un poco de vertical la lee como propulsion.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento")
	float DashUpImpulse = 220.0f;

	/** Segundos entre esquivas. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento")
	float DashCooldown = 1.1f;

	/** Cuantas esquivas caben en un mismo salto, antes de volver a pisar. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento")
	int32 DashesPerAirborne = 1;

	/**
	 * Solo en el aire.
	 *
	 * Es la peticion: la esquiva es de la mochila y va con el salto. En el
	 * suelo el mismo boton corre, que es lo que hace que una sola tecla valga
	 * para las dos cosas sin ambiguedad.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento")
	bool bOnlyWhileFalling = true;

private:
	UFUNCTION()
	void AlAterrizar(const FHitResult& Golpe);

	ACharacter* DuenyoPersonaje() const;

	/** Hacia donde esquivar: la entrada del jugador, y si no hay, a su derecha. */
	FVector DireccionDeEsquiva() const;

	float UltimoDash = -1000.0f;
	int32 DashesGastados = 0;
};
