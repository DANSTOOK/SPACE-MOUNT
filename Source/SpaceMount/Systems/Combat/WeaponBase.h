// Space Mount - Systems/Combat

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeaponBase.generated.h"

class UStaticMeshComponent;
class UDamageType;
class UPointLightComponent;
class UMaterialInterface;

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
	 * No es un cargador: no hay munición que recoger ni recargar a mano. Es
	 * calor, que es lo que tiene sentido en un laser, y se disipa solo.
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

	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma")
	float GetDamage() const { return Damage; }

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

	/** Alcance en cm. 8000 son 80 m: de sobra para el sandbox. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma", meta = (ClampMin = "100.0", Units = "Centimeters"))
	float Range = 8000.0f;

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
	 * Que clase de dano reparte. Es una clase y no un enum para que un escudo
	 * psiquico del Capitulo 2 pueda filtrar sin tocar esta arma.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma")
	TSubclassOf<UDamageType> DamageTypeClass;

	/** Dibuja el rayo en PIE. Es greybox: sin esto no se ve adonde disparas. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|Arma|Depuracion")
	bool bDrawDebugTrace = true;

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

private:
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

	bool bOverheated = false;

	FTimerHandle RelojEnfriado;

	/** Devuelve el calor a cero y vuelve a dejar disparar. */
	void Enfriar();

	/** Coloca el cilindro entre dos puntos y enciende los destellos. */
	void MostrarRayo(const FVector& Desde, const FVector& Hasta, bool bImpacto);

	UFUNCTION()
	void ApagarRayo();

	FTimerHandle RelojRayo;
};
