// Copyright (c) 2026 Kanak Prabhakar. All Rights Reserved.

#include "HazaribaghGaliz.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogHG);

/**
 * Primary module implementation for Hazaribagh Galiz.
 * Why: Registers the C++ runtime module with Unreal Engine's module manager.
 * Flow: Engine loads this module at startup before spawning UHGGameInstance.
 */
class FHazaribaghGalizModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		UE_LOG(LogHG, Log, TEXT("HazaribaghGaliz module started (Team Wanted Level AI)."));
	}

	virtual void ShutdownModule() override
	{
		UE_LOG(LogHG, Log, TEXT("HazaribaghGaliz module shut down."));
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FHazaribaghGalizModule, HazaribaghGaliz, "HazaribaghGaliz");
