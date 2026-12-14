// Copyright Epic Games, Inc. All Rights Reserved.

#include "MageVsZombiesGameMode.h"
#include "MageCrosshair.h"
#include "MageSessionState.h"

AMageVsZombiesGameMode::AMageVsZombiesGameMode()
{
	HUDClass = AMageCrosshair::StaticClass();
	GameStateClass = AMageSessionState::StaticClass();
}
