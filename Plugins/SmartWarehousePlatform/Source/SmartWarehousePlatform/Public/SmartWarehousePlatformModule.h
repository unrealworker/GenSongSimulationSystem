// Copyright 2024 Tracer Interactive, LLC. All Rights Reserved.
#pragma once
#include "Modules/ModuleManager.h"

class ISmartWarehousePlatformModule : public IModuleInterface
{
public:

	static inline ISmartWarehousePlatformModule& Get()
	{
		return FModuleManager::LoadModuleChecked<ISmartWarehousePlatformModule>( "SmartWarehousePlatform" );
	}

	static inline bool IsAvailable()
	{
		return FModuleManager::Get().IsModuleLoaded( "SmartWarehousePlatform" );
	}
};
