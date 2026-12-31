#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "TFDExperienceOrbSettings.generated.h"

class UMaterialInterface;
class UStaticMesh;

/** 모든 게임 맵이 공유하는 구슬 설정. 변경한 값은 다음 월드 초기화부터 적용한다. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Experience Orb"))
class TFDCLONE_API UTFDExperienceOrbSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** XY 평면에서 정사각형 영역 한 변의 길이. */
	UPROPERTY(Config, EditAnywhere, Category = "Region", meta = (ClampMin = "1.0", Units = "cm"))
	float RegionSize = 2000.f;

	/** 영역 액터를 복제할 때 사용할 영역 중심 기준 거리. */
	UPROPERTY(Config, EditAnywhere, Category = "Network", meta = (ClampMin = "1.0", Units = "cm"))
	float ReplicationDistance = 7500.f;

	/** 모든 영역이 공유하는 구슬 메시. */
	UPROPERTY(Config, EditAnywhere, Category = "Visual")
	TSoftObjectPtr<UStaticMesh> OrbMesh;

	/** 비워 두면 메시의 기본 머티리얼을 사용한다. */
	UPROPERTY(Config, EditAnywhere, Category = "Visual")
	TSoftObjectPtr<UMaterialInterface> OrbMaterial;

	/** 구슬 인스턴스의 균일 배율. */
	UPROPERTY(Config, EditAnywhere, Category = "Visual", meta = (ClampMin = "0.01"))
	float OrbScale = 0.2f;
};
