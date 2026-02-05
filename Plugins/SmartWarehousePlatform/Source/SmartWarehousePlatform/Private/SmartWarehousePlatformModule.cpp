// Copyright 2024 Tracer Interactive, LLC. All Rights Reserved.
#include "../Public/SmartWarehousePlatformModule.h"
#include "Modules/ModuleManager.h"

class FSmartWarehousePlatformModule : public ISmartWarehousePlatformModule
{
public:
	virtual void StartupModule() override
	{
		//
	}

	virtual void ShutdownModule() override
	{
		//
	}
};

IMPLEMENT_MODULE(FSmartWarehousePlatformModule, SmartWarehousePlatform);
