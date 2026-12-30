#include "AbilitySystem/Abilities/TFDGA_PrimaryHitscan.h"

#include "Enemy/TFDEnemyBase.h"
#include "TFDCloneCharacter.h"

/*
히트스캔 기본공격 실행
*/
void UTFDGA_PrimaryHitscan::FireShot(ATFDCloneCharacter* Shooter, const FVector& Direction, float Range)
{
	
	//발사 시작점
	const FVector Start =Shooter->GetActorLocation();
	
	//발사 종료점
	const FVector End =Start + Direction * Range;
	
	//충돌 검사
	FHitResult Hit;
	const bool bHit =Shooter->TracePrimary(Hit, Start, End);
	
	//적 명중 여부 확인
	const bool bEnemy =bHit && IsValid(Cast<ATFDEnemyBase>(Hit.GetActor()));

	//디버그 라인 출력
	Shooter->ClientDrawPrimary(Start,bHit ? Hit.ImpactPoint : End,bHit, bEnemy);

	//데미지 적용 
	if (bEnemy)
	{
		ApplyHitDamage(Hit, DamageMultiplier);
	}
}