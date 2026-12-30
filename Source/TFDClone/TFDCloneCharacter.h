// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "AbilitySystemInterface.h"
#include "GameplayTagContainer.h"
#include "Engine/TimerHandle.h"
#include "Engine/NetSerialization.h"
#include "TFDCloneCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UTFDAbilitySystemComponent;
class ATFDEnemyBase;
class UTFDGameplayAbility;
struct FInputActionValue;
struct FOnAttributeChangeData;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A simple player-controllable third person character
 *  Implements a controllable orbiting camera
 */
UCLASS(abstract)
class ATFDCloneCharacter : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;
	
protected:

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MouseLookAction;
	
	/*
	기본 공격
	*/
	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> PrimaryAttackAction;
	
	/*
	자동조준 입력
	*/
	UPROPERTY(EditDefaultsOnly, Category="Input")
	TObjectPtr<UInputAction> AutoAimAction;
	
	/*
	스킬 입력
	*/
	UPROPERTY(EditDefaultsOnly, Category="Input|Skills")
	TObjectPtr<UInputAction> Skill1Action;

	UPROPERTY(EditDefaultsOnly, Category="Input|Skills")
	TObjectPtr<UInputAction> Skill2Action;

	UPROPERTY(EditDefaultsOnly, Category="Input|Skills")
	TObjectPtr<UInputAction> Skill3Action;
	
	UPROPERTY(EditDefaultsOnly, Category="Skills")
	TArray<TSubclassOf<UTFDGameplayAbility>> StartupAbilities;

public:

	/** Constructor */
	ATFDCloneCharacter();	

protected:

	/** Initialize input action bindings */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	/*
	GAS 초기화
	- 서버: PossessedBy / 클라이언트: OnRep_PlayerState
	- ASC는 PlayerState(Owner)에 있고, 이 캐릭터는 Avatar(몸)로 연결된다
	*/
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;
	
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/*
	Test
	*/
	UFUNCTION(CallInEditor, Category="TFD")
	void TestExp25();

	void InitAbilitySystem();
	void GiveStartupAbilities();
	void OnMoveSpeedChanged(const FOnAttributeChangeData& Data);

public:

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	
	/*
	플레이어 사망 여부 확인
	*/
	UFUNCTION(BlueprintPure, Category="TFD|Death")
	bool IsPlayerDead() const;
	
	FVector GetPrimaryShotDirection() const {return PrimaryShotDirection;}
	bool TracePrimary(FHitResult& Hit, const FVector& Start, const FVector& End) const;
	
	UFUNCTION(Client, Unreliable)
	void ClientDrawPrimary(FVector_NetQuantize Start,FVector_NetQuantize Stop, bool bHit, bool bEnemy);
	

private:

	UPROPERTY()
	TObjectPtr<UTFDAbilitySystemComponent> AbilitySystemComponent;

	FDelegateHandle MoveSpeedChangedHandle;
	
	/*
	사망 처리
	*/

	// 체력 소진 이벤트 핸들
	FDelegateHandle OutOfHealthHandle;

	// 사망 태그 변경 이벤트 핸들
	FDelegateHandle DeadTagChangedHandle;

	// 체력이 0이 되었을 때 서버에서 실행
	void HandleOutOfHealth(AActor* Killer, float DamageAmount);

	// 사망 태그 변경 감지
	void OnDeadTagChanged(const FGameplayTag Tag, int32 NewCount);

	// 사망 상태 적용
	void EnterDeadState();

	// GAS 관련 이벤트 바인딩 해제
	void UnbindAbilitySystemEvents();
	
	/*
	자동조준 타이머
	*/
	FTimerHandle AutoAimTimer;

	/*
	현재 자동조준 대상
	*/
	TWeakObjectPtr<ATFDEnemyBase> AutoAimTarget;

	/*
	좌클릭 유지 여부
	*/
	bool bPrimaryHeld = false;

	/*
	자동조준 토글
	*/
	void ToggleAutoAim();

	/*
	자동조준 종료
	*/
	void StopAutoAim();

	/*
	자동조준 갱신
	*/
	void RefreshAutoAim();

	/*
	캐릭터 회전 방식 설정
	*/
	void UpdateAimRotationMode();

	/*
	가장 가까운 적 탐색
	*/
	ATFDEnemyBase* FindNearestEnemy() const;
	
	/*
	현재 기본공격 조준 방향
	*/
	FVector PrimaryShotDirection = FVector::ZeroVector;

	/*
	서버의 다음 공격 가능 시간
	*/
	double NextServerShotTime = 0.0;

	/*
	서버에 기본공격 요청
	*/
	UFUNCTION(Server, Unreliable)
	void ServerTryPrimary(FVector_NetQuantizeNormal AimDirection);

protected:

	/** Called for movement input */
	void Move(const FInputActionValue& Value);

	/** Called for looking input */
	void Look(const FInputActionValue& Value);
	
	/*
	기본 공격 시작
	*/
	void StartPrimaryAttack();
	
	/*
	다음 기본 공격 가능 시간
	*/
	double NextPrimaryFireTime = 0.0;

	/*
	기본공격 요청
	*/
	void RequestPrimaryShot(const FVector& AimDirection);

	/*
	마우스 조준 방향 갱신
	*/
	void UpdatePrimaryAim();

	/*
	기본 공격 종료
	*/
	void StopPrimaryAttack();
	
	/*
	공통 스킬 입력 처리
	*/
	void HandleSkillPressed(FGameplayTag SlotTag);

public:

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles look inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch);

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

public:

	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }
};

