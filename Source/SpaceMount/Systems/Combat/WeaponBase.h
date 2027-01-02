// Space Mount - Systems/Combat

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeaponBase.generated.h"

class UStaticMeshComponent;
class UDamageType;
class UPointLightComponent;
class UMaterialInterface;
class UTexture2D;

/**
 * Como se sostiene un arma. Un fusil de 75 cm empunyado como una pistola deja
 * la culata flotando y la mano izquierda en el aire: cada familia tiene su
 * pose de guardia, y el AnimBP elige por este valor.
 *
 * Es un enum y no el nombre de una animacion porque el arma no tiene por que
 * saber que assets existen: dice que clase de arma es y el AnimBP decide.
 */
UENUM(BlueprintType)
enum class EWeaponGrip : uint8
{
	Pistola  UMETA(DisplayName = "Pistola"),
	Fusil    UMETA(DisplayName = "Fusil"),
	Subfusil UMETA(DisplayName = "Subfusil"),
	Pesada   UMETA(DisplayName = "Arma pesada")
};

/** Aviso de disparo para la presentacion: destello, sonido, decal. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWeaponFired, const FHitResult&, Hit, bool, bImpacto);

/**
 * Solo salta cuando el trazo da en algo que tiene UHealthComponent. Dar a una
 * caja no es acertar a nadie, y el marcador de impacto tiene que distinguirlo.
 * bMortal dice si ese disparo lo ha matado, y MultiplicadorZona por donde
 * entro: 2,5 en la cabeza, 0,6 en un brazo. La UI lo usa para pintar el
 * marcador de otro color en un critico; el danyo ya viene multiplicado.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnTargetHit, AActor*, Blanco, bool, bMortal, float, MultiplicadorZona);

/** El calor del arma ha cambiado: un disparo mas, o ya se ha enfriado. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnHeatChanged, int32, Disparos, int32, Tope, bool, bSobrecalentada);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnReloadChanged, bool, bRecargando, float, Duracion);

/**
 * La familia de diseno del arma, que NO es lo mismo que EWeaponGrip.
 *
 * El agarre dice como se sostiene, y manda en la animacion. La clase dice
 * que papel juega, y manda en el balance: que rangos de dano, cadencia y
 * alcance son razonables para ella. Hoy casi coinciden, pero se separan en
 * cuanto aparezca un arma que rompa el patron —una pistola de francotirador
 * se agarra como pistola y se balancea como sniper—, y al reves: juntarlas
 * obligaria a elegir cual de las dos cosas miente.
 */
UENUM(BlueprintType)
enum class EWeaponClass : uint8
{
	Pistola        UMETA(DisplayName = "Pistola"),
	FusilAsalto    UMETA(DisplayName = "Fusil de asalto"),
	Subfusil       UMETA(DisplayName = "Subfusil"),
	Escopeta       UMETA(DisplayName = "Escopeta"),
	Francotirador  UMETA(DisplayName = "Francotirador")
};

/**
 * Todo lo que se toca para balancear un arma, en una sola pieza.
 *
 * Existe para el panel de pruebas: sin esto, ajustar valores en partida pide
 * un getter y un setter por campo, y anadir una estadistica nueva obliga a
 * tocar el panel. Con la estructura, el panel lee y escribe lo mismo pase lo
 * que pase.
 */
USTRUCT(BlueprintType)
struct FWeaponStats
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma") float Damage = 25.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma") float FireInterval = 0.25f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma") int32 PelletsPerShot = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma") float SpreadDegrees = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma") float EffectiveRange = 2500.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma") float Range = 8000.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma") float MinDamageFraction = 0.45f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma") int32 ShotsBeforeOverheat = 10;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma") float ReloadTime = 1.4f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma") float CooldownTime = 5.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma") float RecoilPitch = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma") float RecoilYaw = 0.0f;
};

/**
 * Arma de rayo instantaneo: el blaster de Matteo y lo que venga despues.
 *
 * Dispara con un trazo de linea, no con proyectil. Un laser recorre la
 * distancia de un disparo en microsegundos, asi que un proyectil viajero
 * seria mentira y ademas costaria un actor por tiro.
 *
 * El arma no sabe quien la lleva ni que tecla la dispara: el componente de
 * equipo le dice "dispara" y ella hace el trazo desde los ojos de su duenyo.
 * Asi vale igual para el jugador y para un enemigo que dispare de vuelta.
 */
UCLASS(Blueprintable, meta = (DisplayName = "Weapon Base"))
class SPACEMOUNT_API AWeaponBase : public AActor
{
	GENERATED_BODY()

public:
	AWeaponBase();

	/** Tope de trazos por disparo, y de rayos visibles. Ver PelletsPerShot. */
	static constexpr int32 MaxPerdigones = 6;

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Arma")
	FOnWeaponFired OnWeaponFired;

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Arma")
	FOnTargetHit OnTargetHit;

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Arma")
	FOnHeatChanged OnHeatChanged;

	/**
	 * Un disparo. Devuelve false si todavia esta en cadencia.
	 * Shooter es quien apunta: de el salen los ojos y a el se le atribuye el dano.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Arma")
	bool Fire(AActor* Shooter);

	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma")
	bool CanFire() const;

	/**
	 * Disparos seguidos antes de que se sobrecaliente. 0 = nunca se calienta.
	 *
	 * No es munición: no hay cargadores que recoger. Es calor, que es lo que
	 * tiene sentido en un laser. Se purga a mano con TryReload, y si lo dejas
	 * llegar al tope se cierra solo durante CooldownTime, que es el castigo.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Calor", meta = (ClampMin = "0"))
	int32 ShotsBeforeOverheat = 10;

	/** Lo que tarda en volver a estar lista tras sobrecalentarse. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Calor", meta = (ClampMin = "0.0", Units = "Seconds"))
	float CooldownTime = 5.0f;

	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma|Calor")
	int32 GetShotsFired() const { return ShotsFired; }

	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma|Calor")
	int32 GetShotsBeforeOverheat() const { return ShotsBeforeOverheat; }

	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma|Calor")
	bool IsOverheated() const { return bOverheated; }

	/** Segundos que faltan para poder disparar. 0 si no esta caliente. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma|Calor")
	float GetCooldownRemaining() const;

	/**
	 * Purgar el calor a mano, antes de que el arma se cierre sola.
	 *
	 * El sobrecalentamiento esta para que no dispares sin fin, y eso se
	 * conserva; lo que faltaba era poder adelantarse. Purgar cuesta
	 * ReloadTime y lo eliges tu, entre tiro y tiro; dejar que llegue al tope
	 * cuesta CooldownTime, que es bastante mas, y no lo eliges. Esa diferencia
	 * es lo que convierte el calor en una decision en vez de en una pausa.
	 *
	 * Devuelve false si ya esta sobrecalentada —ahi ya no hay nada que
	 * decidir—, si ya estas purgando o si el arma esta fria del todo.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Arma|Calor")
	bool TryReload();

	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma|Calor")
	bool IsReloading() const { return bRecargando; }

	/** Segundos que faltan para acabar de purgar. 0 si no estas purgando. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma|Calor")
	float GetReloadRemaining() const;

	/** Lo que cuesta purgar a mano. Siempre menos que CooldownTime. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Calor", meta = (ClampMin = "0.0", Units = "Seconds"))
	float ReloadTime = 1.4f;

	UPROPERTY(BlueprintAssignable, Category = "Space Mount|Arma|Calor")
	FOnReloadChanged OnReloadChanged;

	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma")
	float GetDamage() const { return Damage; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma")
	EWeaponClass WeaponClass = EWeaponClass::Pistola;

	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma")
	EWeaponClass GetWeaponClass() const { return WeaponClass; }

	/** Los valores de balance de este arma, tal como estan ahora. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma|Balance")
	FWeaponStats GetStats() const;

	/**
	 * Escribe los valores en la CLASE, no solo en este actor.
	 *
	 * Va al CDO a proposito: el arma se destruye y se vuelve a generar cada
	 * vez que cambias de ranura, asi que un ajuste escrito solo en el actor
	 * se perderia al enfundar. Escribiendo en la clase, lo que pruebas se
	 * queda puesto hasta que cierres la partida.
	 *
	 * Es para el panel de pruebas: NO persiste al cerrar el editor, que es lo
	 * que se quiere mientras se busca el numero. El valor bueno se copia
	 * luego al Blueprint a mano.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Arma|Balance")
	static void ApplyStatsToClass(TSubclassOf<AWeaponBase> Clase, const FWeaponStats& Nuevos);

	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma|Balance")
	static FWeaponStats GetStatsOfClass(TSubclassOf<AWeaponBase> Clase);

	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma")
	UStaticMeshComponent* GetMesh() const { return MeshComponent; }

protected:
	/** Hook de presentacion. bImpacto distingue dar en algo de tirar al aire. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Space Mount|Arma|Calor", meta = (DisplayName = "On Overheated"))
	void BP_OnOverheated();

	UFUNCTION(BlueprintImplementableEvent, Category = "Space Mount|Arma|Calor", meta = (DisplayName = "On Cooled"))
	void BP_OnCooled();

	UFUNCTION(BlueprintImplementableEvent, Category = "Space Mount|Arma", meta = (DisplayName = "On Fired"))
	void BP_OnFired(const FHitResult& Hit, bool bImpacto);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Space Mount|Arma")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma", meta = (ClampMin = "0.0"))
	float Damage = 25.0f;

	/**
	 * Hasta donde LLEGA el disparo, en cm. Pasado esto no hay trazo.
	 *
	 * Es el alcance maximo, no el bueno: de EffectiveRange en adelante el
	 * dano ya va cayendo. Ver FactorDistancia.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma", meta = (ClampMin = "100.0", Units = "Centimeters"))
	float Range = 8000.0f;

	/**
	 * Hasta donde el arma hace TODO su dano, en cm.
	 *
	 * Es lo que separa un disgregador de una carabina sin tocar el numero de
	 * dano: las dos pegan fuerte, pero una solo a bocajarro. Sin esto las
	 * cuatro armas se sentian iguales a cualquier distancia, que es lo que
	 * hacia que elegir arma diera igual salvo por la cadencia.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma", meta = (ClampMin = "50.0", Units = "Centimeters"))
	float EffectiveRange = 2500.0f;

	/** Que fraccion del dano queda al limite del alcance. 1 = no cae nada. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinDamageFraction = 0.45f;

	/**
	 * Cuanto dano queda a esa distancia, de 0 a 1.
	 *
	 * Plano hasta EffectiveRange y luego recto hasta MinDamageFraction en
	 * Range. Recto y no una curva a proposito: el jugador tiene que poder
	 * aprender donde deja de servir su arma, y una rampa lineal se aprende.
	 */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma")
	float FactorDistancia(float Distancia) const;

	/** Segundos entre disparos. 0.25 son cuatro tiros por segundo. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma", meta = (ClampMin = "0.0", Units = "Seconds"))
	float FireInterval = 0.25f;

	/**
	 * Dispersion del disparo, en grados de semiangulo del cono.
	 *
	 * Cero es punteria perfecta, y es lo que quiere el jugador: su mira esta en
	 * el centro de la pantalla y un laser que no va exactamente ahi se siente
	 * roto. El enemigo es al reves: con cero acierta SIEMPRE, porque traza desde
	 * sus ojos a los tuyos sin nada que lo desvie, y tres enemigos asi te matan
	 * en cuatro segundos. La dispersion vive en el arma y no en la IA para que
	 * un arma enemiga mejor sea simplemente un arma con menos cono.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma", meta = (ClampMin = "0.0", ClampMax = "45.0", Units = "Degrees"))
	float SpreadDegrees = 0.0f;

	/**
	 * Trazos por disparo. 1 es un laser; varios son una escopeta de plasma.
	 *
	 * Con un solo trazo, un arma de corto alcance solo puede diferenciarse por
	 * numeros —mas dano, menos cadencia—, y eso no se SIENTE distinto. Varios
	 * perdigones en un cono si: de cerca entran todos y de lejos ninguno, sin
	 * que haga falta una curva de caida de dano por distancia.
	 *
	 * El dano es POR PERDIGON, no por disparo: cuatro de 18 son 72 a bocajarro.
	 * El tope son seis porque los rayos que se ven son componentes creados en
	 * el constructor, y eso no puede ser un numero variable.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma", meta = (ClampMin = "1", ClampMax = "6"))
	int32 PelletsPerShot = 1;

	/**
	 * Que clase de dano reparte. Es una clase y no un enum para que un escudo
	 * psiquico del Capitulo 2 pueda filtrar sin tocar esta arma.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma")
	TSubclassOf<UDamageType> DamageTypeClass;

	/** Dibuja el rayo en PIE. Es greybox: sin esto no se ve adonde disparas. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Depuracion")
	bool bDrawDebugTrace = true;

	/**
	 * Lo que el arma levanta la punteria por disparo, en grados.
	 *
	 * Va al MANDO, no a la camara: sube de verdad hacia donde apuntas, asi que
	 * una rafaga larga se va alta y hay que corregir. Una sacudida de camara
	 * sola se ve pero no cambia nada, y un arma sin retroceso se siente como
	 * un puntero laser. El enemigo no tiene mando de jugador, asi que esto no
	 * le afecta: su dispersion ya la lleva SpreadDegrees.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Retroceso", meta = (ClampMin = "0.0", ClampMax = "10.0", Units = "Degrees"))
	float RecoilPitch = 0.45f;

	/** Desvio lateral del retroceso, al azar a un lado o al otro. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Retroceso", meta = (ClampMin = "0.0", ClampMax = "10.0", Units = "Degrees"))
	float RecoilYaw = 0.16f;

	/**
	 * Fuerza del golpe de camara. 0 lo apaga.
	 *
	 * Lo aplica UAimCameraComponent, que ya tiene el brazo y la camara a mano
	 * y un Tick que se apaga solo. Un UCameraShake del motor habria pedido un
	 * asset por arma y, en UE 5, el modulo de camaras como dependencia nueva.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Retroceso", meta = (ClampMin = "0.0", ClampMax = "10.0"))
	float CameraKick = 1.0f;

	/**
	 * El numero de dano que sale sobre el blanco. Nulo = no sale ninguno.
	 *
	 * Lo genera el arma y no UHealthComponent porque aqui estan a mano las
	 * tres cosas que el numero necesita: el punto de impacto, el dano ya
	 * multiplicado por la zona y si ese disparo ha matado. OnTakeAnyDamage,
	 * que es a lo que se engancha la vida, no trae punto de impacto.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Dano")
	TSubclassOf<class ADamageNumberActor> DamageNumberClass;

	/**
	 * Si este arma pinta numeros de dano.
	 *
	 * Falso en el arma del enemigo: ver tu propio dano flotando sobre tu cabeza
	 * no dice nada que la barra de vida no diga ya, y con tres enemigos
	 * disparando la pantalla se llena de cifras delante de la mira.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Dano")
	bool bShowDamageNumbers = true;

public:
	/**
	 * La silueta que el medidor de calor pinta en la esquina.
	 *
	 * Va en el ARMA y no escrita en el widget porque el medidor tenia la del
	 * blaster metida a mano: con la carabina en la mano seguia ensenyando una
	 * pistola. El HUD pregunta al arma que lleva puesta y cambia la textura,
	 * asi que un arma nueva solo tiene que traer la suya.
	 *
	 * Soft ref: es una textura de interfaz y no hace falta hasta que se
	 * desenfunda.
	 */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma|HUD")
	UTexture2D* GetHudSilhouette() const;

	/** Que pose de guardia pide esta arma. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma|Animacion")
	EWeaponGrip GetGripPose() const { return GripPose; }

	/** FOV de guardia propio de esta arma. 0 = el del personaje. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma|Camara")
	float GetAimFovOverride() const { return AimFovOverride; }

	/** Brazo de camara propio de esta arma al apuntar. 0 = el del personaje. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma|Camara")
	float GetAimArmOverride() const { return AimArmOverride; }

	/**
	 * La mira de esta arma, cargada ya.
	 *
	 * Va en el arma y no en el HUD por la misma costura que la silueta del
	 * medidor de calor: asi el HUD no tiene que saber que armas existen.
	 * La carga es SINCRONA porque la mira se pinta en el fotograma en que
	 * desenfundas, no un rato despues.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Arma|Camara")
	UTexture2D* GetAimReticle() const { return AimReticle.IsNull() ? nullptr : AimReticle.LoadSynchronous(); }

protected:
	/**
	 * El encuadre que pide esta arma al apuntar, si pide alguno.
	 *
	 * Un rifle de precision y una pistola no se apuntan con el mismo plano, y
	 * el zoom es la mitad de lo que distingue a un arma de otra. Cero quiere
	 * decir "lo que diga el personaje", asi que el blaster no necesita tocar
	 * nada y las armas nuevas solo escriben el valor que cambian.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Camara", meta = (ClampMin = "0.0", ClampMax = "170.0", Units = "Degrees"))
	float AimFovOverride = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Camara", meta = (ClampMin = "0.0", Units = "Centimeters"))
	float AimArmOverride = 0.0f;

	/** Mira propia de esta arma. Vacio = la mira generica del HUD. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Camara")
	TSoftObjectPtr<UTexture2D> AimReticle;

	/** La familia de agarre. Ver EWeaponGrip. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Animacion")
	EWeaponGrip GripPose = EWeaponGrip::Pistola;

	/** La textura de la silueta. Ver GetHudSilhouette. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|HUD")
	TSoftObjectPtr<UTexture2D> HudSilhouette;

public:
	/** De donde sale el rayo: la boca del canyon, en el mundo. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma")
	FVector GetMuzzleLocation() const;

protected:
	/** Si la malla trae este socket, manda el; si no, se usa MuzzleOffset. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Canyon")
	FName MuzzleSocketName = TEXT("Muzzle");

	/**
	 * La boca en coordenadas locales de la malla, para armas sin socket.
	 *
	 * Hace falta porque los sockets de una StaticMesh no se pueden crear desde
	 * Python, y el blaster llego sin ninguno. Un vector en el Blueprint del arma
	 * resuelve lo mismo y se ajusta mirando el modelo.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Canyon")
	FVector MuzzleOffset = FVector::ZeroVector;

public:
	/** Como queda el arma respecto al hueso de la mano al desenfundar. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma")
	const FTransform& GetHandGripTransform() const { return HandGripTransform; }

protected:
	/**
	 * Posicion y giro del arma en el hueso de la mano.
	 *
	 * El acople deja el origen de la malla justo en el hueso, y el origen del
	 * blaster no esta en la empunyadura: sin esto el arma sale metida dentro de
	 * la mano. Los valores salen de medir el agarre contra el puno en Blender,
	 * no de moverlo a ojo en el editor.
	 *
	 * La escala se deja fuera: la lleva la malla, y mezclarla aqui repetiria el
	 * lio de escalas del casco.
	 */
	/**
	 * El rayo que se ve. Es un cilindro estirado entre el canyon y el impacto,
	 * no un sistema de particulas: una particula por disparo pide un asset de
	 * Niagara, y un laser instantaneo es literalmente un segmento. Se enciende
	 * al disparar y se apaga solo a los BeamLifetime segundos.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Space Mount|Arma|Efectos")
	TObjectPtr<UStaticMeshComponent> BeamMesh;

	/**
	 * Los seis rayos, contando el de arriba como el primero.
	 *
	 * Son seis componentes fijos y no uno por perdigon creado al vuelo porque
	 * los componentes nativos se crean en el constructor: su numero no puede
	 * depender de una propiedad que un Blueprint hijo cambie. Un arma de un
	 * solo trazo solo usa el primero y los otros cinco no cuestan nada
	 * mientras esten ocultos.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Space Mount|Arma|Efectos")
	TArray<TObjectPtr<UStaticMeshComponent>> BeamMeshes;

	/**
	 * Material del rayo. Vacio = el del cilindro del motor, que es gris mate.
	 *
	 * Es una soft ref y no una clase fija porque el material vive en Content y
	 * el C++ no deberia depender de que exista para poder disparar. Al
	 * arrancar se hace una instancia dinamica y se le escribe BeamColor, asi
	 * que un material sirve para las cuatro armas y cada una sale de su color
	 * sin crear cuatro instancias a mano.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Efectos")
	TSoftObjectPtr<UMaterialInterface> BeamMaterial;

	/** Fogonazo en la boca del arma. Se apaga con el rayo. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Space Mount|Arma|Efectos")
	TObjectPtr<UPointLightComponent> MuzzleFlash;

	/** Chispazo en el punto de impacto. Va suelto para poder quedarse alli. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Space Mount|Arma|Efectos")
	TObjectPtr<UPointLightComponent> ImpactFlash;

	/** Grosor del rayo, en centimetros de radio. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Efectos", meta = (ClampMin = "0.1", Units = "Centimeters"))
	float BeamRadius = 1.6f;

	/**
	 * Lo que dura el rayo a la vista. Un laser de verdad no dura nada, pero
	 * por debajo de dos fotogramas no se ve en absoluto a 60 Hz.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Efectos", meta = (ClampMin = "0.01", Units = "Seconds"))
	float BeamLifetime = 0.06f;

	/** Color del rayo y de los dos destellos. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Efectos")
	FLinearColor BeamColor = FLinearColor(1.0f, 0.22f, 0.08f, 1.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Agarre")
	FTransform HandGripTransform;

	virtual void BeginPlay() override;

private:
	/**
	 * Un trazo de los de un disparo: aplica dano, saca el numero y deja el
	 * rayo colocado. Devuelve true si dio en algo.
	 *
	 * Esta aparte del Fire para que un arma de perdigones no sea un Fire
	 * distinto: el calor, el retroceso y la cadencia pasan una vez por disparo
	 * y esto pasa una vez por perdigon.
	 */
	bool Perdigon(AActor* Shooter, const FVector& PuntoMira, int32 Indice, FHitResult& OutHit);

	/** Instancia dinamica del material del rayo, con el color ya escrito. */
	UPROPERTY()
	TObjectPtr<class UMaterialInstanceDynamic> MaterialRayo;

	/** Sube la punteria y sacude la camara de quien acaba de disparar. */
	void Retroceder(AActor* Shooter);

	/**
	 * De donde sale y adonde va el disparo.
	 *
	 * Usa GetActorEyesViewPoint, igual que el interactor: en un peon poseido
	 * devuelve la rotacion del controlador, que con camara en tercera persona
	 * es hacia donde apuntas y no hacia donde mira el cuerpo. Disparar desde la
	 * boca del arma apuntaria a otro sitio que la mira.
	 */
	void GetAimLine(AActor* Shooter, FVector& OutStart, FVector& OutEnd) const;

	/** Ultimo disparo, en tiempo de mundo. Mas barato que un temporizador. */
	float LastFireTime = -1000.0f;

	/** Disparos acumulados desde el ultimo enfriado. */
	int32 ShotsFired = 0;

	bool bRecargando = false;

	FTimerHandle RelojRecarga;

	void AcabarRecarga();

	bool bOverheated = false;

	FTimerHandle RelojEnfriado;

	/** Devuelve el calor a cero y vuelve a dejar disparar. */
	void Enfriar();

	/** Coloca el cilindro entre dos puntos y enciende los destellos. */
	void MostrarRayo(int32 Indice, const FVector& Desde, const FVector& Hasta, bool bImpacto);

	UFUNCTION()
	void ApagarRayo();

	FTimerHandle RelojRayo;
};
