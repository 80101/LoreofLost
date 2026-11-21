/** @file
 * @brief （概要）AI判断時の入力・候補評価・選択理由を記録する診断データ。
 */
#include "AiDecisionDiagnostics.h"
#include <algorithm>
#include <cmath>

namespace AiDecisionDiagnostics
{
	namespace
	{
		template<class T> const char* Utf8(const T* text) { return reinterpret_cast<const char*>(text); }
		/** @brief （概要）高さを除いて距離と向きを計算する。 */
		float Distance(Vector3 a, Vector3 b) { a.y = b.y = 0; return (a - b).Length(); }
		Vector3 Unit(Vector3 value) { value.y = 0; if (value.LengthSquared() < 0.0001f) return Vector3::UnitX; value.Normalize(); return value; }
		/** @brief （概要）候補外は待機より優先し、複数の理由を残す。 */
		void Reject(Candidate& c, Reason reason) { c.status = Status::Rejected; c.reasons |= reason; }
		void Wait(Candidate& c, Reason reason) { if (c.status != Status::Rejected) c.status = Status::Waiting; c.reasons |= reason; }
	}

	Candidates Build(const Input& in)
	{
		Candidates result{};
		const auto& u = in.observed;
		const float speed = (std::max)(1.0f, u.enemyMoveSpeed);
		const float range = (std::max)(1.0f, u.attackRange);
		const float resourceDistance = Distance(in.self, in.resource);
		const float playerDistance = Distance(in.self, in.player);
		const Vector3 resourceSide = Unit(in.self - in.resource);
		for (std::size_t i = 0; i < result.size(); ++i)
		{
			auto& c = result[i];
			c.action = static_cast<Action>(i);
			c.destination = in.self;
			c.resourceTarget = c.action == Action::AutoResource || c.action == Action::ApproachResource ||
				c.action == Action::QResource || c.action == Action::QBoth || c.action == Action::GuardResource;
			c.resourceGeneration = c.resourceTarget ? in.observedGeneration : -1;
			const bool q = c.action == Action::QResource || c.action == Action::QBoth || c.action == Action::QPlayer;
			if (c.resourceTarget)
			{
				if (!u.resourceActive && !u.resourceSoon) Reject(c, NoResource);
				else if (!u.resourceActive) Wait(c, Preview);
				else if (!in.currentResourceActive || in.observedGeneration != in.currentGeneration) Reject(c, StaleResource);
			}
			if (c.action == Action::AutoResource)
			{
				if (resourceDistance > range) Reject(c, OutOfRange);
			}
			else if (c.action == Action::ApproachResource)
			{
				if (resourceDistance <= range) Reject(c, AlreadyInRange);
				else
				{
					c.destination = in.resource + resourceSide * (range * 0.9f);
					Wait(c, OutOfRange);
				}
			}
			else if (c.action == Action::AttackPlayer)
				c.destination = playerDistance > range ? in.player + Unit(in.self - in.player) * (range * 0.9f) : in.self;
			else if (c.action == Action::GuardResource)
				c.destination = in.resource + resourceSide * (range * 0.75f);
			else if (c.action == Action::Retreat)
			{
				/** @details （詳細）既に安全な距離なら現在地を保ち、安全確保のために相手へ近づかない。 */
				if (in.territoryDanger) c.destination = Vector3(in.map.Left() + in.bodyRadius + 5, in.self.y, in.self.z);
				else if (playerDistance < range + 25) c.destination = in.player + Unit(in.self - in.player) * (range + 25);
			}
			if (q)
			{
				if (c.resourceTarget && !u.resourceActive) Reject(c, Preview);
				if ((c.action == Action::QResource && !u.qCanHitResource) ||
					(c.action == Action::QPlayer && !in.qPlayerLine)) Reject(c, OutOfRange);
				if (c.action == Action::QBoth && !u.qCanHitBoth) Reject(c, NoBothLine);
				c.direction = c.action == Action::QBoth ? in.qBothDirection :
					(c.action == Action::QResource ? in.qResourceDirection : Unit(in.player - in.self));
				c.waitSeconds = (std::max)(0.0f, in.qCooldownSeconds);
				c.releaseSeconds = in.qWindupSeconds;
				c.flightSeconds = (c.action == Action::QPlayer ? playerDistance :
					(c.action == Action::QBoth ? in.qBothFlightDistance : in.qResourceFlightDistance)) / (std::max)(1.0f, in.qSpeed);
				c.exposureSeconds = in.qWindupSeconds + in.qRecoverySeconds;
				c.bothTargets = c.action == Action::QBoth;
			}
			else
			{
				c.approachSeconds = Distance(in.self, c.destination) / speed;
				if (c.action == Action::AutoResource || c.action == Action::ApproachResource || c.action == Action::AttackPlayer)
				{
					c.waitSeconds = (std::max)(0.0f, u.enemyAttackCooldown);
					c.releaseSeconds = in.autoReleaseSeconds;
					c.flightSeconds = Distance(c.destination, c.action == Action::AttackPlayer ? in.player : in.resource) /
						(std::max)(1.0f, in.autoSpeed);
					c.exposureSeconds = c.approachSeconds + in.autoReleaseSeconds;
				}
				if (c.approachSeconds > 0) Wait(c, OutOfRange);
			}
			c.completionSeconds = (std::max)(c.approachSeconds, c.waitSeconds) + c.releaseSeconds + c.flightSeconds;
			if (c.resourceTarget && !u.resourceActive)
				c.completionSeconds = (std::max)(c.approachSeconds, (std::max)(c.waitSeconds, in.resourceSpawnSeconds)) + c.releaseSeconds + c.flightSeconds;
			if (c.waitSeconds > 0) Wait(c, Cooldown);
			if (in.locked)
			{
				Wait(c, ActionLocked);
				c.waitSeconds = (std::max)(c.waitSeconds, in.lockRemainingSeconds);
				c.completionSeconds = (std::max)(c.completionSeconds,
					c.waitSeconds + c.approachSeconds + c.releaseSeconds + c.flightSeconds);
			}
			if (u.enemyHP <= 0 || u.playerHP <= 0) Reject(c, Dead);
			const float response = (std::max)(0.0f, u.playerAttackCooldown) +
				(std::max)(0.0f, Distance(c.destination, in.player) - range) / (std::max)(1.0f, u.playerMoveSpeed) + in.playerReleaseSeconds;
			c.retaliationRisk = response < c.exposureSeconds;
			if (c.destination.x < in.map.minX || c.destination.x > in.map.maxX ||
				c.destination.z < in.minZ || c.destination.z > in.maxZ) Reject(c, InvalidGoal);
		}
		return result;
	}

	Input Scenario(int index)
	{
		Input in;
		in.self = Vector3(100, 0, 0); in.player = Vector3(-200, 0, 0); in.resource = Vector3::Zero;
		in.map.map = 1;
		auto& u = in.observed;
		u.attackRange = 150; u.qRange = 350; u.enemyMoveSpeed = u.playerMoveSpeed = 100;
		u.enemyHP = u.playerHP = 5; u.resourceActive = u.canAttack = u.canPoke = true;
		u.neutralMap = true;
		u.qCanHitResource = true;
		in.currentResourceActive = true; in.currentGeneration = in.observedGeneration = 1;
		in.autoReleaseSeconds = in.playerReleaseSeconds = 0.3f; in.autoSpeed = 800;
		in.qWindupSeconds = 0.4f; in.qRecoverySeconds = 0.3f; in.qSpeed = 600;
		in.qResourceDirection = in.qBothDirection = Vector3(-1, 0, 0);
		if (index == 0) in.self.x = 250; // 通常攻撃は届かず、Qは届く。
		if (index == 1) { in.player.x = -260; u.playerAttackCooldown = 1.5f; }
		if (index == 2) { in.player.x = -80; u.qCanHitBoth = true; }
		if (index == 3) { in.player = Vector3(80, 0, 90); u.enemyHP = 1; }
		if (index == 4) u.enemyResources = 4;
		u.distance = Distance(in.self, in.player); u.resourceDistance = Distance(in.self, in.resource);
		u.playerResourceDistance = Distance(in.player, in.resource);
		u.playerNearNeutralResource = u.playerResourceDistance <= u.attackRange * 1.5f;
		in.qPlayerLine = u.distance <= u.qRange;
		in.qResourceFlightDistance = in.qBothFlightDistance = u.resourceDistance;
		return in;
	}

	const char* Name(Action a)
	{
		const char* names[] = { Utf8(u8"その場で通常攻撃取得"), Utf8(u8"接近して通常攻撃取得"), Utf8(u8"Qで資源取得"), Utf8(u8"Qで両取り"),
			Utf8(u8"相手を通常攻撃／接近して妨害"), Utf8(u8"位置を保って資源を守る"), Utf8(u8"取得を諦め安全を取る"), Utf8(u8"Qで相手を牽制") };
		return names[static_cast<std::size_t>(a)];
	}
	const char* ReasonText(Reason reason)
	{
		switch (reason)
		{
		case NoResource: return Utf8(u8"資源なし・出現もまだ先");
		case Preview: return Utf8(u8"出現待ち（Qは今撃たない）");
		case StaleResource: return Utf8(u8"観測した資源は取得済み／別の資源");
		case OutOfRange: return Utf8(u8"射程外または目的地への移動が必要");
		case AlreadyInRange: return Utf8(u8"既に射程内なので接近は不要");
		case Cooldown: return Utf8(u8"攻撃の再使用待ち");
		case ActionLocked: return Utf8(u8"通常攻撃発射動作／Qのため・硬直中");
		case NoBothLine: return Utf8(u8"現在位置から両方を通る射線なし");
		case InvalidGoal: return Utf8(u8"目的地がマップ外／歩けない");
		case Dead: return Utf8(u8"いずれかのキャラクターが死亡");
		default: return Utf8(u8"条件成立");
		}
	}

	const char* LegacyReason(AiStateMachine::State state, const Input& in)
	{
		const auto& c = in.observed;
		using State = AiStateMachine::State;
		if (state == State::Resource)
		{
			if (!c.resourceActive && !c.resourceSoon) return Utf8(u8"資源なし・出現もまだ先");
			if (c.style == 3 && c.canAttack && c.distance <= c.attackRange + 20)
				return Utf8(u8"改良型の固定条件：近い相手を攻撃可能なので資源取得を除外");
			return Utf8(u8"資源優先型の固定条件：至近距離の相手が通常攻撃準備中");
		}
		if (state == State::Attack)
			return !c.canAttack ? Utf8(u8"通常攻撃を開始できない（待ち時間・動作固定）") : Utf8(u8"相手までの距離が通常射程＋160以上");
		if (state == State::Poke)
		{
			if (!c.canPoke) return Utf8(u8"Qを開始できない（待ち時間・動作固定）");
			if (c.resourceActive && c.qCanHitResource) return Utf8(u8"Q取得候補を含めた評価結果を確認");
			if (c.style == 2 && !c.playerInEnemyTerritory && !(c.neutralMap && c.playerNearNeutralResource))
				return Utf8(u8"資源優先型の固定条件：相手狙いQを許可する状況ではない");
			if (c.resourceBlocksPoke && !(c.style == 3 && (c.playerTargetsResource || c.playerAttackWindup)))
				return Utf8(u8"近くの資源のため相手狙いQを温存する条件");
			return Utf8(u8"相手狙いQの距離条件外／資源狙いQの射線・出現条件も不成立");
		}
		if (state == State::ContestResource)
		{
			if (c.style != 3) return Utf8(u8"現行AIでは資源妨害は改良型のみ候補にする");
			if (!c.resourceActive && !c.resourceSoon) return Utf8(u8"資源なし・出現もまだ先");
			if (c.canAttack && c.distance <= c.attackRange + 20) return Utf8(u8"近い相手を攻撃可能なので資源妨害を除外");
			return Utf8(u8"相手の資源取得指示・勝利直前・資源までの距離条件を満たさない");
		}
		return Utf8(u8"現行AIの撤退候補条件（敵陣・攻撃待ち・近距離の危険・HP差）に該当しない");
	}
}
