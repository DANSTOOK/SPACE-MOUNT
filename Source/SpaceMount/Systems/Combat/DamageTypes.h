// Space Mount - Systems/Combat

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/DamageType.h"
#include "DamageTypes.generated.h"

/**
 * Los tipos de dano son CLASES, no un enum.
 *
 * Es regla del proyecto y tiene una razon concreta: el Capitulo 2 mete el
 * Proyecto Valkiria, con poderes psiquicos y escudos que paran unas cosas y
 * otras no. Con un enum, cada resistencia nueva obliga a tocar el switch de
 * todos los que reciben dano; con clases, un escudo pregunta
 * "IsA(UDamageType_Psychic)" y nadie mas se entera.
 *
 * Ademas UDamageType ya viaja dentro del evento de dano del motor, asi que
 * llega solo hasta OnTakeAnyDamage sin inventarse un canal aparte.
 */

/** Laser: lo que dispara el blaster. Instantaneo, de linea. */
UCLASS(meta = (DisplayName = "Dano por laser"))
class SPACEMOUNT_API UDamageType_Laser : public UDamageType
{
	GENERATED_BODY()
};

/** Termico: calor, plasma, reentrada. Reservado para el Capitulo 2. */
UCLASS(meta = (DisplayName = "Dano termico"))
class SPACEMOUNT_API UDamageType_Thermal : public UDamageType
{
	GENERATED_BODY()
};

/** Desintegracion atomica: el arma alienigena del Capitulo 3. */
UCLASS(meta = (DisplayName = "Desintegracion atomica"))
class SPACEMOUNT_API UDamageType_AtomicDisintegration : public UDamageType
{
	GENERATED_BODY()
};

/** Psiquico: los mutados por Moscovio. Atraviesa la armadura. */
UCLASS(meta = (DisplayName = "Dano psiquico"))
class SPACEMOUNT_API UDamageType_Psychic : public UDamageType
{
	GENERATED_BODY()
};

/** Asfixia y vacio: sin traje no se sobrevive. Lo usara el Capitulo 1. */
UCLASS(meta = (DisplayName = "Dano por vacio"))
class SPACEMOUNT_API UDamageType_Vacuum : public UDamageType
{
	GENERATED_BODY()
};
