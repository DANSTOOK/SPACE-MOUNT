// Space Mount - Core

#include "Core/SpaceMountSaveGame.h"

FText USpaceMountSaveGame::GetResumen() const
{
	return FText::FromString(FString::Printf(TEXT("%s  -  %s"),
		*Mapa.ToString(),
		*GuardadoEn.ToString(TEXT("%d/%m/%Y %H:%M"))));
}
