// Space Mount - Systems/Combat

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeaponBase.generated.h"

class UStaticMeshComponent;
class UDamageType;

/** Aviso de disparo para la presentacion: destello, sonido, decal. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWeaponFired, const FHitResult&, Hit, bool, bImpacto);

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

	/**
	 * Un disparo. Devuelve false si todavia esta en cadencia.
	 * Shooter es quien apunta: de el salen los ojos y a el se le atribuye el dano.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Arma")
	bool Fire(AActor* Shooter);

	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma")
	bool CanFire() const;

	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma")
	float GetDamage() const { return Damage; }

	UFUNCTION(BlueprintPure, Category = "Space Mount|Arma")
	UStaticMeshComponent* GetMesh() const { return MeshComponent; }

protected:
	/** Hook de presentacion. bImpacto distingue dar en algo de tirar al aire. */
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
};
