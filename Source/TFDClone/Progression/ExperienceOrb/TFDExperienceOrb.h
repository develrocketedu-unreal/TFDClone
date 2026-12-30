#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "GameFramework/Actor.h"
#include "Engine/TimerHandle.h"
#include "Progression/ExperienceOrb/TFDExperienceOrbAttraction.h"
#include "TFDExperienceOrb.generated.h"

class USphereComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class ETFDExperienceOrbState : uint8
{
	Inactive,   // 풀에서 대기
	Waiting,    // 필드에서 플레이어 접근 대기
	Attracting, // 한 플레이어에게 흡수되는 중
	Collecting  // 서버에서 획득 처리 중
};

/** 같은 액터를 재사용할 때도 현재 드롭의 위치와 상태를 함께 전달한다. */
USTRUCT()
struct FTFDExperienceOrbData
{
	GENERATED_BODY()

	UPROPERTY()
	ETFDExperienceOrbState State = ETFDExperienceOrbState::Inactive;

	UPROPERTY()
	FVector_NetQuantize10 DropLocation = FVector::ZeroVector;

	UPROPERTY()
	float ExpAmount = 0.f;

	UPROPERTY()
	int32 ActivationId = 0;

	UPROPERTY()
	FTFDExperienceOrbAttraction Attraction;
};

/** 활성화와 반환은 서버가 결정한다. 경험치 계산은 기존 성장 컴포넌트가 담당한다. */
UCLASS()
class TFDCLONE_API ATFDExperienceOrb : public AActor
{
	GENERATED_BODY()

public:
	ATFDExperienceOrb();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category="TFD|ExperienceOrb")
	ETFDExperienceOrbState GetOrbState() const { return OrbData.State; }

	UFUNCTION(BlueprintPure, Category="TFD|ExperienceOrb")
	float GetExpAmount() const { return OrbData.ExpAmount; }

	UFUNCTION(BlueprintPure, Category="TFD|ExperienceOrb")
	int32 GetActivationId() const { return OrbData.ActivationId; }

	/** 비활성 구슬만 새 위치에 배치할 수 있다. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="TFD|ExperienceOrb")
	bool ActivateOrb(const FVector& DropLocation, float ExpAmount);

	/** 이전 드롭에서 예약된 작업이 재사용된 구슬을 반환하지 못하도록 번호를 검사한다. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="TFD|ExperienceOrb")
	bool DeactivateOrb(int32 ExpectedActivationId);

protected:
	virtual void BeginPlay() override;
	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;
	virtual void NotifyActorEndOverlap(AActor* OtherActor) override;

private:
#if WITH_DEV_AUTOMATION_TESTS
	friend class FTFDExperienceOrbCollectionTest;
#endif

	UPROPERTY(VisibleAnywhere, Category="TFD|ExperienceOrb")
	TObjectPtr<USphereComponent> PickupSphere;

	UPROPERTY(VisibleAnywhere, Category="TFD|ExperienceOrb")
	TObjectPtr<UStaticMeshComponent> OrbMesh;

	/** 맵에 직접 배치한 인스턴스에만 적용한다. 0이면 비활성 상태로 시작한다. */
	UPROPERTY(EditInstanceOnly, Category="TFD|ExperienceOrb", meta=(ClampMin="0.0"))
	float PlacedExpAmount = 5.f;

	UPROPERTY(Transient, ReplicatedUsing=OnRep_OrbData)
	FTFDExperienceOrbData OrbData;

	UFUNCTION()
	void OnRep_OrbData();

	UPROPERTY(EditDefaultsOnly, Category="TFD|ExperienceOrb", meta=(ClampMin="0.01", Units="s"))
	float AttractionDuration = 0.25f;

	FTimerHandle AttractionTimer;

	/** 지급에 실패한 캐릭터만 범위를 벗어날 때까지 제외한다. 서버에서만 사용한다. */
	TArray<TWeakObjectPtr<AActor>> FailedRecipients;

	void ApplyOrbState();
	void UpdateAttraction(int32 ExpectedActivationId);
	void TryCollectOrb(int32 ExpectedActivationId);
	void ReturnToWaiting();
};
