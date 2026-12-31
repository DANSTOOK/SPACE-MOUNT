// Space Mount - Systems/Combat

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AimCameraComponent.generated.h"

class USpringArmComponent;
class UCameraComponent;

/**
 * El encuadre de apuntar, interpolado, y el cuerpo que no se voltea.
 *
 * Antes esto eran diez nodos `set` repartidos entre el Started y el Completed
 * del IA_Aim del personaje: brazo de camara, offset, FOV y los dos modos de
 * rotacion, escritos dos veces cada uno. Dos listas que hay que mantener
 * iguales a mano acaban divergiendo, y ademas saltaban de golpe en un
 * fotograma.
 *
 * Por que un Tick aqui, con lo que dice la regla del proyecto: la regla
 * prohibe Tick para inventario, dano y crafteo, que es logica de juego. Esto
 * es presentacion pura, y ademas el Tick NO esta encendido: nace apagado y
 * solo se enciende mientras hay una mezcla en marcha, que dura unas dos
 * decimas. En reposo el componente no cuesta nada. La alternativa en
 * Blueprint, un Timeline, cuesta un asset y no se puede montar por MCP.
 */
UCLASS(ClassGroup = (SpaceMount), meta = (BlueprintSpawnableComponent, DisplayName = "Aim Camera Component"))
class SPACEMOUNT_API UAimCameraComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAimCameraComponent();

	/**
	 * Entrar o salir de la guardia. Idempotente: llamarlo dos veces con el
	 * mismo valor no reinicia la mezcla a medias.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Camara")
	void SetAiming(bool bNuevoApuntando);

	UFUNCTION(BlueprintPure, Category = "Space Mount|Camara")
	bool IsAiming() const { return bApuntando; }

	/**
	 * Arma fuera o guardada. Es lo que decide si el cuerpo se queda de
	 * espaldas a la camara, y va SEPARADO de SetAiming a proposito.
	 *
	 * Apuntar y llevar el arma fuera no son lo mismo en este juego: el clic
	 * derecho desenfunda y hace zoom, pero al soltarlo el arma se queda en la
	 * mano —nadie llama a TryHolster— y solo se guarda al cambiar de ranura.
	 * Atando el bloqueo al boton, en cuanto lo soltabas el personaje volvia a
	 * mirar adonde anda: al retroceder se daba la vuelta y disparaba de cara a
	 * la camara, que es justo lo que habia que quitar. Atado al arma, con el
	 * blaster en la mano el cuerpo nunca se voltea.
	 */
	UFUNCTION(BlueprintCallable, Category = "Space Mount|Camara")
	void SetWeaponReady(bool bNuevoArmaFuera);

	UFUNCTION(BlueprintPure, Category = "Space Mount|Camara")
	bool IsWeaponReady() const { return bArmaFuera; }

	/** Cierto mientras la camara todavia se esta moviendo hacia su destino. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|Camara")
	bool IsBlending() const { return IsComponentTickEnabled(); }

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Distancia de la camara en reposo. Se lee del Blueprint al arrancar. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Camara|Reposo", meta = (ClampMin = "0.0", Units = "Centimeters"))
	float ArmLengthHip = 400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Camara|Reposo", meta = (ClampMin = "5.0", ClampMax = "170.0", Units = "Degrees"))
	float FovHip = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Camara|Reposo")
	FVector SocketOffsetHip = FVector::ZeroVector;

	/**
	 * El encuadre de guardia. A 220 cm con 65 de FOV el semiancho del cuadro
	 * es de 140 cm, asi que 50 de desplazamiento lateral deja al personaje a un
	 * 36% del centro: en el tercio izquierdo, con el arma a la vista.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Camara|Guardia", meta = (ClampMin = "0.0", Units = "Centimeters"))
	float ArmLengthAim = 220.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Camara|Guardia", meta = (ClampMin = "5.0", ClampMax = "170.0", Units = "Degrees"))
	float FovAim = 65.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Camara|Guardia")
	FVector SocketOffsetAim = FVector(0.0f, 50.0f, 30.0f);

	/**
	 * El encuadre de ARMA FUERA SIN APUNTAR, a medio camino entre la cadera y
	 * la guardia.
	 *
	 * Antes solo habia dos encuadres y el de guardia duraba lo que durara el
	 * boton derecho: al soltarlo la camara volvia del todo a la cadera aunque
	 * el blaster siguiera en la mano, asi que llevar arma no se notaba en
	 * pantalla. Con tres estados el arma fuera ya acerca y ladea la camara
	 * —que es lo que hace cualquier tercera persona con arma— y mantener el
	 * boton cierra el plano del todo.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Camara|Arma fuera", meta = (ClampMin = "0.0", Units = "Centimeters"))
	float ArmLengthReady = 300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Camara|Arma fuera", meta = (ClampMin = "5.0", ClampMax = "170.0", Units = "Degrees"))
	float FovReady = 80.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Camara|Arma fuera")
	FVector SocketOffsetReady = FVector(0.0f, 35.0f, 15.0f);

	/**
	 * Velocidad de la mezcla, en unidades de FInterpTo. 10 son unas dos
	 * decimas de segundo hasta quedarse dentro del margen de corte.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Camara", meta = (ClampMin = "0.5", ClampMax = "50.0"))
	float BlendSpeed = 10.0f;

	/**
	 * Lo rapido que el cuerpo gira para ponerse de espaldas a la camara, en
	 * grados por segundo. No es un salto: con bUseControllerDesiredRotation el
	 * personaje persigue el yaw del mando a esta velocidad, que es lo que hace
	 * cualquier tercera persona con arma. Poniendo bUseControllerRotationYaw
	 * el cuerpo se teletransportaba al yaw de la camara en un fotograma, y eso
	 * es el tiron que se veia al empezar a apuntar andando de lado.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Space Mount|Camara", meta = (ClampMin = "30.0", ClampMax = "2000.0"))
	float AimTurnRate = 720.0f;

private:
	/** Coge el brazo y la camara del dueno y guarda su encuadre de reposo. */
	void Resolver();

	/** Pone en el movimiento el modo de rotacion que toca. */
	void AplicarRotacion(bool bEnGuardia);

	/**
	 * El encuadre al que toca ir. Un solo sitio lo decide, para que el Tick no
	 * repita la escalera de estados tres veces, una por propiedad.
	 */
	void Destino(float& OutBrazo, float& OutFov, FVector& OutOffset) const;

	UPROPERTY()
	TObjectPtr<USpringArmComponent> Brazo;

	UPROPERTY()
	TObjectPtr<UCameraComponent> Camara;

	bool bApuntando = false;
	bool bArmaFuera = false;
	bool bReposoLeido = false;
};
