#include "Bullet.h"
#include <cassert>
#include "MapChipField.h"

using namespace KamataEngine;

void Bullet::Initialize(Model* model, Camera* camera, const Vector3& position, const Vector3& velocity, float maxDistance) {
	assert(model);
	model_ = model;
	camera_ = camera;

	worldTransform_.Initialize();
	worldTransform_.translation_ = position;
	worldTransform_.scale_ = {0.7f, 0.7f, 0.7f}; // 弾の大き
	velocity_ = velocity;
	isDead_ = false;
	deathTimer_ = 0.0f;
	startPosition_ = position;
	maxDistance_ = maxDistance;
}

void Bullet::Update() {
	if (isDead_) {
		return;
	}
	float kDeltaTime = 1.0f / 60.0f;

	// 移動処理
	worldTransform_.translation_ += velocity_;

	Vector3 diff = worldTransform_.translation_ - startPosition_;
	float distSq = (diff.x * diff.x) + (diff.y * diff.y) + (diff.z * diff.z);

	if (distSq >= maxDistance_ * maxDistance_) {
		isDead_ = true;
		return;
	}

	// 一定時間（3秒）経過したら消滅
	deathTimer_ += kDeltaTime;
	if (deathTimer_ >= kLifeTime) {
		isDead_ = true;
	}

	WorldTransformUpdate(worldTransform_);

	CheckMapCollision();
}

void Bullet::Draw() {
	if (!isDead_)
	{
		model_->Draw(worldTransform_, *camera_);
	}
}

Vector3 Bullet::GetWorldPosition() const { return {worldTransform_.matWorld_.m[3][0], worldTransform_.matWorld_.m[3][1], worldTransform_.matWorld_.m[3][2]}; }

void Bullet::CheckMapCollision()
{

	if (!mapChipField_)
		return;

	// 弾の現在座標からマップチップのインデックスを取得
	MapChipField::IndexSet indexSet = mapChipField_->GetMapChipIndexSetByPosition(worldTransform_.translation_);

	// インデックス位置のマップチップ種別を取得
	MapChipType type = mapChipField_->GetMapChipTypeByIndex(indexSet.xIndex, indexSet.yIndex);

	
	if (type == MapChipType::kBlock) {
		isDead_ = true;
	}

}

AABB Bullet::GetAABB() const {
	Vector3 worldPos = GetWorldPosition();
	float halfW = kWidth / 2.0f;
	float halfH = kHeight / 2.0f;

	AABB aabb;
	aabb.min = {worldPos.x - halfW, worldPos.y - halfH, worldPos.z - halfW};
	aabb.max = {worldPos.x + halfW, worldPos.y + halfH, worldPos.z + halfW};
	return aabb;
}

void Bullet::OnCollision() 
{

	isDead_ = true;

}