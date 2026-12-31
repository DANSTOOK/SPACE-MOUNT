// Space Mount - Systems/Combat

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Perception/AIPerceptionTypes.h"
#include "EnemyAIController.generated.h"

class UAIPerceptionComponent;
class UAISenseConfig_Sight;

/**
 * El enemigo te ve y te dispara. Nada mas, a proposito.
 *
 * No hay Behavior Tree. Un arbol de comportamiento paga su coste cuando hay
 * varias ramas que elegir — patrullar, cubrirse, huir, pedir ayuda — y aqui
 * hay dos estados: te veo o no te veo. Cuando el capitulo 2 pida cobertura y
 * flanqueo, esto se sustituye por un arbol y el enemigo no se entera, porque
 * disparar sigue siendo cosa de AEnemyBase.
 *
 * La vista es UAIPerceptionComponent y no un trazo propio: trae de serie el
 * cono, la distancia de perder de vista y el recuerdo del ultimo sitio donde
 * te vio, y avisa por evento en vez de obligar a sondear cada fotograma.
 */
UCLASS(meta = (DisplayName = "Enemy AI Controller"))
class SPACEMOUNT_API AEnemyAIController : public AAIController
{
	GENERATED_BODY()

public:
	AEnemyAIController();

	/** A quien esta disparando ahora mismo, o nulo. */
	UFUNCTION(BlueprintPure, Category = "Space Mount|IA")
	AActor* GetTarget() const { return Target; }

protected:
	virtual void BeginPlay() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result) override;

	/** Hasta donde te ve. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|IA|Vista", meta = (ClampMin = "100.0", Units = "Centimeters"))
	float SightRadius = 2200.0f;

	/**
	 * Siempre mayor que SightRadius. Si fueran iguales, un jugador parado en
	 * el borde entraria y saldria de la vista varias veces por segundo.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|IA|Vista", meta = (ClampMin = "100.0", Units = "Centimeters"))
	float LoseSightRadius = 2800.0f;

	/** Medio cono, en grados: 70 son 140 de campo visual. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|IA|Vista", meta = (ClampMin = "5.0", ClampMax = "180.0"))
	float VisionAngle = 70.0f;

	/**
	 * Lo que tarda en reaccionar desde que te ve. Sin esto el primer disparo
	 * sale el mismo fotograma en que asomas y no hay forma de esquivarlo.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|IA|Combate", meta = (ClampMin = "0.0", Units = "Seconds"))
	float ReactionTime = 0.7f;

	/** Segundos entre disparos. El arma tiene ademas su propia cadencia. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|IA|Combate", meta = (ClampMin = "0.1", Units = "Seconds"))
	float FireInterval = 1.1f;

	/**
	 * Radio en el que busca el siguiente punto al que andar. Es alrededor de
	 * donde esta AHORA, no de donde nacio: asi el enemigo deambula en vez de
	 * volver siempre al mismo sitio.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|IA|Patrulla", meta = (ClampMin = "100.0", Units = "Centimeters"))
	float PatrolRadius = 1400.0f;

	/** Lo que se para al llegar antes de elegir otro punto. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|IA|Patrulla", meta = (ClampMin = "0.0", Units = "Seconds"))
	float PatrolPause = 1.8f;

	/**
	 * A que distancia se planta cuando te ve. Mas lejos que esto, avanza; mas
	 * cerca, se queda quieto y dispara.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|IA|Combate", meta = (ClampMin = "100.0", Units = "Centimeters"))
	float CombatDistance = 700.0f;

	/**
	 * Falso = al verte se planta en el sitio y no se mueve mas.
	 *
	 * Estaba asi de serie, y era el fallo: Enganchar llamaba a StopMovement, de
	 * modo que el enemigo NUNCA disparaba andando. Se paraba en seco, giraba y
	 * entonces tiraba, lo que desde fuera se lee como que no dispara mientras
	 * camina. Ahora avanza y dispara a la vez.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|IA|Combate")
	bool bAdvancesInCombat = true;

	/** Falso = se queda clavado donde este. Util para un centinela. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Space Mount|IA|Patrulla")
	bool bPatrols = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Space Mount|IA")
	TObjectPtr<UAIPerceptionComponent> Percepcion;

private:
	UFUNCTION()
	void AlPercibir(AActor* Actor, FAIStimulus Stimulus);

	/** Fija el blanco, encara y arranca la tanda de disparos. */
	void Enganchar(AActor* Blanco);

	/** Suelta el blanco y para el reloj. */
	void Soltar();

	UFUNCTION()
	void Disparar();

	/** Acerca o planta al enemigo segun lo lejos que estes. */
	void ReposicionarEnCombate();

	/** Elige un punto alcanzable al azar y anda hasta el. */
	UFUNCTION()
	void Patrullar();

	/** Andando el cuerpo mira adonde va; disparando, adonde apunta. */
	void MirarPorDondeAnda(bool bAndando);

	UPROPERTY()
	TObjectPtr<UAISenseConfig_Sight> Vista;

	UPROPERTY()
	TObjectPtr<AActor> Target;

	FTimerHandle RelojDisparo;
	FTimerHandle RelojPatrulla;
};
