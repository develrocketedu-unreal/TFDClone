#pragma once

#include "CoreMinimal.h"
#include "TFDExperienceOrbAttraction.generated.h"

class AActor;
class ATFDCloneCharacter;
class ATFDPlayerState;

enum class ETFDOrbAttractionResult : uint8
{
	Moving,
	Arrived,
	LostTarget
};

/** 구슬의 복제 데이터에 포함한다. 서버가 정한 대상만 전송하고 이동은 각 기기에서 재현한다. */
USTRUCT()
struct FTFDExperienceOrbAttraction
{
	GENERATED_BODY()

	/** 서버에서 먼저 접근한 유효한 플레이어 한 명만 등록한다. */
	bool TryStart(AActor* Candidate);

	/** 흡수 상태에 진입할 때 이 기기의 게임 시각을 기록한다. */
	void BeginMovement(const AActor& Orb);

	/** 서버가 대상의 생존 여부를 다시 확인한다. 호출자는 종료 시 타이머를 해제한다. */
	ETFDOrbAttractionResult Advance(AActor& Orb, const FVector& DropLocation, float Duration) const;

	/** 서버에서만 사용한다. 흡수 도중 소유자가 바뀌면 nullptr을 반환한다. */
	ATFDPlayerState* GetEligibleRecipient() const;

private:
	UPROPERTY()
	TObjectPtr<ATFDCloneCharacter> Target = nullptr;

	UPROPERTY(NotReplicated)
	double LocalStartTime = 0.0;

	UPROPERTY(NotReplicated)
	TWeakObjectPtr<ATFDPlayerState> InitialPlayerState;
};
