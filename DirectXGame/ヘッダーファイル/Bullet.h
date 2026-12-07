#pragma once
#include "KamataEngine.h"
#include "MyMath.h"

class MapChipField;

class Bullet {
public:
	void Initialize(KamataEngine::Model* model, KamataEngine::Camera* camera, const KamataEngine::Vector3& position, const KamataEngine::Vector3& velocity, float maxDistance = 10.0f);
	void Update();
	void Draw();
	bool IsDead() const { return isDead_; }
	AABB GetAABB() const;
	void OnCollision();
	KamataEngine::Vector3 GetWorldPosition() const;

	void SetMapChipField(MapChipField* mapChipField) { mapChipField_ = mapChipField; }
	

private:
	KamataEngine::Model* model_ = nullptr;
	KamataEngine::Camera* camera_ = nullptr;
	KamataEngine::WorldTransform worldTransform_;
	KamataEngine::Vector3 velocity_ = {0.0f, 0.0f, 0.0f};

	bool isDead_ = false;
	float deathTimer_ = 0.0f;
	const float kLifeTime = 1.5f; // 3秒経過したら自動消滅

	// 当たり判定用のサイズ設定
	const float kWidth = 0.4f;
	const float kHeight = 0.4f;

	KamataEngine::Vector3 startPosition_ = {};//発射時の座標
	float maxDistance_ = 30.0f;//有効距離

	void CheckMapCollision();

	MapChipField* mapChipField_ = nullptr;
};