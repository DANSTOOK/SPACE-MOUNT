// Space Mount - Systems/Movement

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "JetpackDashComponent.generated.h"

class ACharacter;
class UPointLightComponent;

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

	/**
	 * Empuje lateral, en cm/s.
	 *
	 * Es alto a proposito porque dura poco: ver DashDuration. Lo que hace que
	 * una esquiva se sienta como una esquiva y no como un planeo es que el
	 * pico sea fuerte y se corte, no que el empujon sea suave y eterno.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento")
	float DashImpulse = 900.0f;

	/**
	 * Empuje hacia arriba que acompana al lateral. CERO en la Luna.
	 *
	 * La idea era que un poco de vertical leyera como propulsion, y en la
	 * Tierra funcionaria. Con 1,62 m/s2 no: 220 cm/s de empuje vertical son
	 * 2*220/162 = 2,7 SEGUNDOS extra en el aire, y multiplicado por el lateral
	 * eso convertia la esquiva en un vuelo de veinte metros. La sensacion de
	 * propulsion la dan ahora el fogonazo y el golpe de camara, que no tocan
	 * la fisica.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento")
	float DashUpImpulse = 0.0f;

	/** Segundos entre esquivas. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento")
	float DashCooldown = 0.9f;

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

	/**
	 * Lo que dura la rafaga antes de cortarse, en segundos.
	 *
	 * Esto es lo que arregla el vuelo lunar. Un LaunchCharacter suelta una
	 * velocidad y nadie la frena: en la Luna el rozamiento del aire no existe
	 * y el control aereo es 0,15, asi que esa velocidad se conserva hasta
	 * tocar suelo. Al acabar la rafaga se recorta la horizontal, y entonces la
	 * esquiva tiene un alcance que no depende de a que altura la hiciste.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento", meta = (ClampMin = "0.05", ClampMax = "1.0", Units = "Seconds"))
	float DashDuration = 0.22f;

	/** Que fraccion de la velocidad horizontal sobrevive al corte. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DashEndSpeedFraction = 0.15f;

	/** Amplitud del golpe de camara al esquivar. 0 lo apaga. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento|Aviso", meta = (ClampMin = "0.0"))
	float CameraKick = 1.4f;

	/** Brillo del fogonazo de la mochila. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento|Aviso", meta = (ClampMin = "0.0"))
	float FlashIntensity = 14000.0f;

	/** Alcance del fogonazo, en cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento|Aviso", meta = (ClampMin = "0.0", Units = "Centimeters"))
	float FlashRadius = 420.0f;

	/** Color del fogonazo. El cian es el del jetpack. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento|Aviso")
	FLinearColor FlashColor = FLinearColor(0.25f, 0.85f, 1.0f, 1.0f);

	/** Donde cuelga el fogonazo respecto al actor: a la espalda y a su altura. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento|Aviso")
	FVector FlashOffset = FVector(-34.0f, 0.0f, 48.0f);

private:
	UFUNCTION()
	void AlAterrizar(const FHitResult& Golpe);

	ACharacter* DuenyoPersonaje() const;

	/** Hacia donde esquivar: la entrada del jugador, y si no hay, a su derecha. */
	FVector DireccionDeEsquiva() const;

	/** Corta la rafaga y apaga el fogonazo. Va por temporizador, no por Tick. */
	void AcabarImpulso();

	/** El fogonazo de la mochila. Nace apagado y solo vive DashDuration. */
	UPROPERTY()
	TObjectPtr<UPointLightComponent> Fogonazo;

	FTimerHandle RelojImpulso;

	float UltimoDash = -1000.0f;
	int32 DashesGastados = 0;
};
