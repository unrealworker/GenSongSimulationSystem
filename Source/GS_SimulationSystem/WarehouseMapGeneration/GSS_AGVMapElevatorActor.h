#pragma once

#include "CoreMinimal.h"
#include "GSS_AGVMapPointActorBase.h"
#include "GSS_AGVMapElevatorActor.generated.h"

/** category=4 的默认 AGV 地图电梯表现，使用排除工具自带的 Cube 网格。 */
UCLASS(BlueprintType, Blueprintable)
class GS_SIMULATIONSYSTEM_API AGSSAGVMapElevatorActor : public AGSSAGVMapPointActorBase
{
	GENERATED_BODY()

public:
	AGSSAGVMapElevatorActor();
};
