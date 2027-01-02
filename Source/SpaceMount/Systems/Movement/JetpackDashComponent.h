// Space Mount - Systems/Movement

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "JetpackDashComponent.generated.h"

class ACharacter;
class UPointLightComponent;

/**
 * Hacia donde se esquiva, RESPECTO AL PERSONAJE.
 *
 * Se manda al Blueprint para que elija animacion. Va como enum y no como
 * vector porque quien lo recibe solo necesita saber cual de cuatro clips
 * poner; clasificar el vector en cada sitio que lo escuche seria repetir la
 * misma decision en varios grafos.
 */
UENUM(BlueprintType)
enum class EDashDirection : uint8
{
	Adelante	UMETA(DisplayName = "Adelante"),
	Atras		UMETA(DisplayName = "Atras"),
	Izquierda	UMETA(DisplayName = "Izquierda"),
	Derecha		UMETA(DisplayName = "Derecha")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnDashed, FVector, Direccion, EDashDirection, Sentido);

/** El jetpack se enciende o se apaga. Para el HUD y para el Niagara. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnJetpackChanged, bool, bActivo);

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

	/**
	 * Lo que queda de enfriado como fraccion: 1 listo, 0 recien gastado.
	 *
	 * Existe para la barra del HUD. Va aqui y no en el widget porque el
	 * widget no tiene por que saber cuanto dura el enfriado de cada cuerpo
	 * celeste ni de cada mochila.
	 */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Movimiento")
	float GetDashCooldownFraction() const;

	/**
	 * Enciende el propulsor vertical: el SEGUNDO espacio, mantenido, en el
	 * aire. No es un doble salto —no hay impulso de golpe—, es empuje
	 * mientras aguantes y mientras quede combustible.
	 *
	 * Devuelve false si estas en el suelo, si ya esta encendido, si el
	 * enfriado corre o si no queda combustible.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Movimiento")
	bool TryJetpack();

	/** Lo apaga. Se llama al soltar la tecla y al aterrizar. */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Movimiento")
	void StopJetpack();

	UFUNCTION(BlueprintPure, Category = "Space Mount|Movimiento")
	bool IsJetpackActive() const { return bJetpackActivo; }

	/** Combustible que queda, 0..1. Para la barra del HUD. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Movimiento")
	float GetJetpackFraction() const;

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Movimiento")
	FOnDashed OnDashed;

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Movimiento")
	FOnJetpackChanged OnJetpackChanged;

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

	/**
	 * Cuanto vale la esquiva segun hacia donde va, multiplicando a DashImpulse.
	 *
	 * Una esquiva sirve para APARTARSE, asi que de lado y hacia atras tiene
	 * que rendir mas que hacia delante; hacia delante no esquiva nada, solo
	 * acorta distancia, y si valiera igual el jugador la usaria para correr.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento", meta = (ClampMin = "0.1", ClampMax = "2.0"))
	float DashForwardScale = 0.75f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento", meta = (ClampMin = "0.1", ClampMax = "2.0"))
	float DashSideScale = 1.15f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento", meta = (ClampMin = "0.1", ClampMax = "2.0"))
	float DashBackScale = 1.25f;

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

	/**
	 * Aceleracion del propulsor vertical, en cm/s2.
	 *
	 * Es aceleracion y no un impulso de golpe a proposito: un impulso seria
	 * un doble salto, y lo que se pidio es mantener la tecla y subir. Ademas
	 * una aceleracion se lee igual en cualquier cuerpo celeste -- en la Luna
	 * compite contra 162 y en la Tierra contra 981, asi que el jetpack es
	 * util en los dos sitios sin tocar el numero.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento|Jetpack", meta = (ClampMin = "0.0"))
	float JetpackAccel = 1150.0f;

	/** Tope de subida, en cm/s. Sin tope el jetpack es un ascensor infinito. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento|Jetpack", meta = (ClampMin = "0.0"))
	float JetpackMaxClimb = 330.0f;

	/** Cuanto aguanta encendido, en segundos. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento|Jetpack", meta = (ClampMin = "0.05"))
	float JetpackSeconds = 0.9f;

	/** Desde que se apaga hasta que se puede volver a encender. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento|Jetpack", meta = (ClampMin = "0.0"))
	float JetpackCooldown = 2.0f;

	/**
	 * Cada cuanto empuja, en segundos.
	 *
	 * Va por temporizador repetido y no por Tick: la regla del proyecto deja
	 * el Tick para presentacion, y ademas un paso fijo hace que el empuje no
	 * dependa de los fotogramas por segundo.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento|Jetpack", meta = (ClampMin = "0.008", ClampMax = "0.1"))
	float JetpackPaso = 0.02f;

	/** Amplitud del golpe de camara al esquivar. 0 lo apaga. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Movimiento|Aviso", meta = (ClampMin = "0.0"))
	float CameraKick = 1.4f;

	/**
	 * EL FOGONAZO SE HA QUITADO.
	 *
	 * Era una luz puntual cian a la espalda, y en partida se veia como un
	 * destello azul raro: una luz sin malla que la emita no parece un
	 * propulsor, parece un fallo de iluminacion. El aviso de la esquiva lo
	 * dan ahora el golpe de camara, la animacion por sentido y la barra de
	 * enfriado del HUD, que son las tres cosas que el jugador si relaciona
	 * con lo que acaba de pulsar.
	 *
	 * Cuando la mochila sea una malla aparte con toberas, el efecto va ahi:
	 * un Niagara en cada tobera, que si se lee como propulsion.
	 */

private:
	UFUNCTION()
	void AlAterrizar(const FHitResult& Golpe);

	ACharacter* DuenyoPersonaje() const;

	/** Hacia donde esquivar: la entrada del jugador, y si no hay, a su derecha. */
	FVector DireccionDeEsquiva() const;

	/** Corta la rafaga. Va por temporizador, no por Tick. */
	void AcabarImpulso();

	/** Un empuje del jetpack. Lo llama el temporizador repetido. */
	void PulsoJetpack();

	/** Clasifica el vector contra el frente del personaje. */
	EDashDirection SentidoDe(const FVector& Hacia) const;

	FTimerHandle RelojImpulso;
	FTimerHandle RelojJetpack;

	float UltimoDash = -1000.0f;
	int32 DashesGastados = 0;

	bool bJetpackActivo = false;
	float JetpackRestante = 0.0f;
	float UltimoJetpack = -1000.0f;
};
