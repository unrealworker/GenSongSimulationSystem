#pragma once

#include "MovieSceneCapture.h"
#include "GSDTMovieSceneCapture.generated.h"

UCLASS()
class UGSDTMovieSceneCapture : public UMovieSceneCapture
{
	GENERATED_BODY()

public:
	void ReleaseViewportReference()
	{
		InitSettings.Reset();
	}
};
