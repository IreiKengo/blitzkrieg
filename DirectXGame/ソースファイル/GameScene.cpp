#include "GameScene.h"
#include "Bullet.h"
#include "CameraController.h"
#include "DeathParticles.h"
#include "Enemy.h"
#include "Fade.h"
#include "HitEffect.h"
#include "ModelManager.h"
#include "Player.h"
#include "Skydome.h"
#include <cmath>
#include <numbers>

using namespace KamataEngine;

void GameScene::Initialize() {
	ModelManager::GetInstance()->GetModel("block");
	ModelManager::GetInstance()->GetModel("deathParticle");

	// ワールドトランスフォームの初期化
	worldTransform_.Initialize();

	// カメラの初期化
	// camera_.farZ = 1400;
	camera_.Initialize();

	// マップチップフィールド
	mapChipField_ = new MapChipField;
	mapChipField_->LoadMapChipCsv("Resources/blocks.csv");

	blockBounds = mapChipField_->GetBlockBoundsWorld();

	// 自キャラの生成
	player_ = new Player();
	// 自キャラの初期化

	player_->SetModel(ModelManager::GetInstance()->GetModel("player", true), ModelManager::GetInstance()->GetModel("attack_effect", true), ModelManager::GetInstance()->GetModel("enemyBullet"));
	player_->SetBulletlist(&playerBullets_);
	player_->SetMapChipField(mapChipField_);

	// 座標をマップチップ番号で指定
	Vector3 playerPosition = mapChipField_->GetMapChipPositionByIndex(1, 18);
	player_->SetGameScene(this);
	player_->Initialize(&camera_, playerPosition);

	// デバッグカメラの生成
	debugCamera_ = new DebugCamera(WinApp::kWindowWidth, WinApp::kWindowHeight);

	// 天球の生成
	skydome_ = new Skydome();
	// 天球の初期化
	skydome_->Initialize(ModelManager::GetInstance()->GetModel("skydome", true), &camera_);

	GenerateBlocks();

	// カメラコントローラーの初期化
	// 生成
	CController_ = new CameraController();
	// 初期化
	CController_->Initialize(&camera_);
	CController_->SetTargetOffset({-0.0f, 2.0f, -20.0f});

	CameraController::Rect cameraArea = {blockBounds.left + 12.0f, blockBounds.right - 12.0f, blockBounds.bottom + 6.0f, blockBounds.top + 6.0f};
	CController_->SetMovableArea(cameraArea);

	float centerWorldY = mapChipField_->GetBlockCenterYWorld();
	CController_->SetDirectionY(centerWorldY);

	// 追従対象をセット
	CController_->SetTarget(player_);

	// リセット
	CController_->Reset();

	std::vector<EnemySpawnData> enemySpawnList = {
	    {17, 14, Enemy::Type::kCharge},
	    {26, 13, Enemy::Type::kShot  },
	    {35, 10, Enemy::Type::kShot},
	    //{d63, 13, Enemy::Type::kShot  },
	    //{71, 12, Enemy::Type::kCharge},
	    //{83, 12, Enemy::Type::kShot  },
	    //{83, 17, Enemy::Type::kCharge},
	    //{60, 1,  Enemy::Type::kShot  },
	    //{72, 1,  Enemy::Type::kCharge},
	    //{93, 1,  Enemy::Type::kShot  }
	};
	SpawnEnemies(enemySpawnList);

	// ゲームプレイフェーズから開始
	phase_ = Phase::kFadeIn;

	fade_ = new Fade();
	fade_->Initialize();
	fade_->Start(Fade::Status::FadeIn, 1.0f);

	HitEffect::SetModel(ModelManager::GetInstance()->GetModel("particle"));
	HitEffect::SetCamera(&camera_);

	startTimer_ = 3.0f;

	result = GameResult::None;

	operateSprite = Sprite::Create(TextureManager::Load("UI/operate.png"), {0.0f, 0.0f});
	conditionsSprite = Sprite::Create(TextureManager::Load("UI/ClearConditions.png"), {420.0f, 0.0f});
	remainingNumberSprite = Sprite::Create(TextureManager::Load("UI/remainingNumber.png"), {0.0f, 650.0f});

	for (int i = 0; i < 10; ++i) {

		std::string filePath = std::format("UI/RedNumbers/{}.png", i);
		numbersSprite[i] = Sprite::Create(TextureManager::Load(filePath), {140.0f, 650.0f});
	}

	for (int i = 0; i < 4; ++i) {

		std::string filePath = std::format("UI/BlackNumbers/{}.png", i);
		countDownSprite[i] = Sprite::Create(TextureManager::Load(filePath), {140.0f, 650.0f});
	}

	arrowSprite_ = Sprite::Create(TextureManager::Load("UI/arrow.png"), {640.0f, 600.0f}, {1.0f, 1.0f, 1.0f, 1.0f}, {0.5f, 0.5f});

	arrowSprite_->SetSize({100.0f, 100.0f});

	// サウンドデータの読み込み
	BGMHandle = Audio::GetInstance()->LoadWave("BGM/GameBGM.wav");

	voiceHandle = Audio::GetInstance()->PlayWave(BGMHandle, true, 0.5f);

	isClearSlow_ = false;
	clearTimer_ = 0.0f;
	gTimeScale = 1.0f;
}

void GameScene::Update() {
	float kDeltaTime = 1.0f / 60.0f;

	// デスフラグの立ったエフェクトを削除
	hitEffects_.remove_if([](HitEffect* hitEffect) {
		if (hitEffect->IsDead()) {
			delete hitEffect;

			return true;
		}
		return false;
	});

	deathParticles_.remove_if([](DeathParticles* particles) {
		if (particles->IsFinished()) {
			delete particles;
			return true;
		}
		return false;
	});

	// デバッグカメラの更新
	debugCamera_->Update();
#ifdef _DEBUG

	if (Input::GetInstance()->TriggerKey(DIK_G)) {
		// フラグをトグル
		isDebugCameraActive_ = !isDebugCameraActive_;
	}

#endif

	switch (phase_) {
	case Phase::kFadeIn:
		fade_->Update();
		if (fade_->IsFinished()) {
			fade_->Start(Fade::Status::FadeOut, 1.0f);
		//CController_->StartStartDirection(10.0f);
			phase_ = Phase::kPlay;
		}
		// 天球の更新
		skydome_->Update();

		// 自キャラの更新
		player_->Update();
		// 敵の更新
		for (Enemy* enemy : enemies_) {
			enemy->Update(player_);
		}

		//// カメラコントローラーの更新
		CController_->Update();
		// カメラの処理
		if (isDebugCameraActive_) {
			camera_.matView = debugCamera_->GetCamera().matView;
			camera_.matProjection = debugCamera_->GetCamera().matProjection;
			// ビュープロジェクション行列の転送
			camera_.TransferMatrix();
		}
		// ブロックの更新
		for (std::vector<WorldTransform*>& worldTransformBlockLine : worldTransformBlocks_) {
			for (WorldTransform*& worldTransformBlock : worldTransformBlockLine) {
				if (!worldTransformBlock)
					continue;

				// アフィン変換～DirectXに転送
				WorldTransformUpdate(*worldTransformBlock);
			}
		}

		break;
	case Phase::kStartDirection:

		skydome_->Update();
		CController_->Update();

		// ブロックの更新
		for (std::vector<WorldTransform*>& worldTransformBlockLine : worldTransformBlocks_) {
			for (WorldTransform*& worldTransformBlock : worldTransformBlockLine) {
				if (!worldTransformBlock)
					continue;
				WorldTransformUpdate(*worldTransformBlock);
			}
		}

		if (CController_->IsDirectionFinished()) {
			startTimer_ -= 1.0f / 60.0f;

			// 0秒以下になったらゲームプレイフェーズへ移行
			if (startTimer_ <= 0.0f) {
				startTimer_ = 0.0f;
				phase_ = Phase::kPlay;
			}
		}

		break;
	case Phase::kPlay:

		if (isClearSlow_) {
			clearTimer_ += kDeltaTime;
			gTimeScale = kSlowTimeScale;
		} else {
			gTimeScale = 1.0f;
		}

		// 天球の更新
		skydome_->Update();
		// 自キャラの更新
		player_->Update();
		// 敵の更新
		for (Enemy* enemy : enemies_) {
			enemy->Update(player_);
		}
		for (auto& bullet : enemyBullets_) {
			bullet->Update();
		}

		for (auto& bullet : playerBullets_) {
			bullet->Update();
		}

		// すべての当たり判定を行う
		if (!isClearSlow_) {
			CheckAllCollisions();

			bool allEnemiesDefeated = true;
			for (Enemy* enemy : enemies_) {
				if (!enemy->IsDefeated()) {
					allEnemiesDefeated = false;
					break;
				}
			}

			if (allEnemiesDefeated) {
				isClearSlow_ = true;
				clearTimer_ = 0.0f;
				gTimeScale = kSlowTimeScale;

				CameraController::Rect zoomCameraArea = {blockBounds.left, blockBounds.right, blockBounds.bottom + 4.0f, blockBounds.top + 10.0f};
				CController_->SetMovableArea(zoomCameraArea);

				CController_->SetTargetOffset({0.0f, -1.5f, -10.0f});

				// 弾を全て消す
				for (auto bullet : enemyBullets_) {
					delete bullet;
				}
				enemyBullets_.clear();
				for (auto bullet : playerBullets_) {
					delete bullet;
				}
				playerBullets_.clear();
			}
		}

		// カメラコントローラーの更新
		CController_->Update();
		if (isClearSlow_) {

			camera_.UpdateMatrix();
		}
		// カメラの処理
		if (isDebugCameraActive_) {
			camera_.matView = debugCamera_->GetCamera().matView;
			camera_.matProjection = debugCamera_->GetCamera().matProjection;
			// ビュープロジェクション行列の転送
			camera_.TransferMatrix();
		}
		// ブロックの更新
		for (std::vector<WorldTransform*>& worldTransformBlockLine : worldTransformBlocks_) {
			for (WorldTransform*& worldTransformBlock : worldTransformBlockLine) {
				if (!worldTransformBlock)
					continue;

				// アフィン変換～DirectXに転送
				WorldTransformUpdate(*worldTransformBlock);
			}
		}

		for (HitEffect* hitEffect : hitEffects_) {
			hitEffect->Update();
		}

		for (DeathParticles* particles : deathParticles_) {
			particles->Update();
		}

		UpdateEnemyArrow();

		break;
	case Phase::kDeath:
		// 天球の更新
		skydome_->Update();

		player_->Update();

		// 敵の更新
		for (Enemy* enemy : enemies_) {
			enemy->Update(player_);
		}

		// カメラコントローラーの更新
		CController_->Update();

		for (HitEffect* hitEffect : hitEffects_) {
			hitEffect->Update();
		}

		for (DeathParticles* particles : deathParticles_) {
			particles->Update();
		}

		break;
	case Phase::kFadeOut:
		fade_->Update();
		if (fade_->IsFinished()) {
			if (result == GameResult::Clear) {
				sceneNo = CLEAR;
			} else {
				sceneNo = OVER;
			}
			isFinished_ = true;
		}

		// 天球の更新
		skydome_->Update();
		// カメラコントローラーの更新
		CController_->Update();
		// 敵の更新
		for (Enemy* enemy : enemies_) {
			enemy->Update(player_);
		}

		for (HitEffect* hitEffect : hitEffects_) {
			hitEffect->Update();
		}

		for (DeathParticles* particles : deathParticles_) {
			particles->Update();
		}

		break;
	}

	ChangePhase();

	// デスフラグの立った敵を削除
	enemies_.remove_if([this](Enemy* enemy) {
		if (enemy->IsDead()) {
			CreateDeathParticles(enemy->GetWorldPosition());
			delete enemy;
			return true;
		}
		return false;
	});

	// 消滅した弾を削除
	enemyBullets_.remove_if([](Bullet* bullet) {
		if (bullet->IsDead()) {
			delete bullet;
			return true;
		}
		return false;
	});

	playerBullets_.remove_if([](Bullet* bullet) {
		if (bullet->IsDead()) {
			delete bullet;
			return true;
		}
		return false;
	});
}

void GameScene::Draw() {
	// ここにシーンの描画処理を書く

	// DirectX共通インスタンスの取得
	DirectXCommon* dxCommon = DirectXCommon::GetInstance();

	// 3Dモデル描画前処理
	Model::PreDraw(dxCommon->GetCommandList());

	// ここに3Dモデルインスタンスの描画処理を記述する

	// 天球の描画
	skydome_->Draw();

	Model* modelBlock = ModelManager::GetInstance()->GetModel("block");
	// ブロックの描画
	for (std::vector<WorldTransform*>& worldTransformBlockLine : worldTransformBlocks_) {
		for (WorldTransform*& worldTransformBlock : worldTransformBlockLine) {
			if (!worldTransformBlock)
				continue;

			modelBlock->Draw(*worldTransformBlock, camera_);
		}
	}

	// 敵の描画
	for (Enemy* enemy : enemies_) {
		enemy->Draw();
	}

	for (auto& bullet : enemyBullets_) {
		bullet->Draw();
	}

	// 自キャラの描画
	if (!player_->IsDead()) {
		player_->Draw();
	}

	for (auto& bullet : playerBullets_) {
		bullet->Draw();
	}

	for (DeathParticles* particles : deathParticles_) {
		particles->Draw();
	}

	for (HitEffect* hitEffect : hitEffects_) {
		hitEffect->Draw();
	}

	// 3Dモデル描画後処理
	Model::PostDraw();

	Sprite::PreDraw(dxCommon->GetCommandList());

	if (!isClearSlow_) {

		operateSprite->Draw();
		conditionsSprite->Draw();
		remainingNumberSprite->Draw();

		// 残り数の表示
		int remainingEnemies = static_cast<int>(enemies_.size());
		NumbersDraw(numbersSprite, remainingEnemies, {150.0f, 650.0f});

		if (phase_ == Phase::kStartDirection && CController_->IsDirectionFinished()) {
			int count = static_cast<int>(std::ceil(startTimer_));
			if (count >= 1 && count <= 3) {

				Vector2 size = {150.0f, 200.0f};
				countDownSprite[count]->SetSize({size.x, size.y});

				NumbersDraw(countDownSprite, count, {600.0f, 250.0f});
			}
		}

		if (phase_ == Phase::kPlay && !enemies_.empty() && player_ && !player_->IsDead()) {
			if (arrowSprite_) {
				arrowSprite_->Draw();
			}
		}
	}

	Sprite::PostDraw();

	fade_->Draw();
}

void GameScene::GenerateBlocks() {

	// 要素数
	uint32_t numBlockVirtical = mapChipField_->GetNumBlockVirtical();
	uint32_t numBlockHorizontal = mapChipField_->GetNumBlockHorizontal();
	// 要素数を変更する
	// 列数を設定(縦方向のブロック数)
	worldTransformBlocks_.resize(numBlockVirtical);
	for (uint32_t i = 0; i < numBlockVirtical; ++i) {
		// 1列の要素数を設定（横方向のブロック数）
		worldTransformBlocks_[i].resize(numBlockHorizontal);
	}

	// ブロックの生成
	for (uint32_t i = 0; i < numBlockVirtical; ++i) {
		for (uint32_t j = 0; j < numBlockHorizontal; ++j) {

			if (mapChipField_->GetMapChipTypeByIndex(j, i) == MapChipType::kBlock) {
				WorldTransform* worldTransform = new WorldTransform;
				worldTransform->Initialize();
				worldTransformBlocks_[i][j] = worldTransform;
				worldTransformBlocks_[i][j]->translation_ = mapChipField_->GetMapChipPositionByIndex(j, i);
			}
		}
	}
}

void GameScene::CheckAllCollisions() {
#pragma region 自キャラと敵キャラの当たり判定
	// 判定対象1と2の座標
	AABB aabb1, aabb2;

	// 自キャラの座標
	aabb1 = player_->GetAABB();

	// 自キャラと敵弾すべての当たり判定
	for (Enemy* enemy : enemies_) {
		if (enemy->IsCollisionDisabled())
			// コリジョン向こうの敵はスキップ
			continue;

		// 敵弾の座標
		aabb2 = enemy->GetAABB();

		// AABB同士の交差判定
		if (IsCollision(aabb1, aabb2)) {
			// 自キャラの衝突時関数を呼び出す
			player_->OnCollision(enemy);
			// 敵の衝突時関数を呼び出す
			enemy->OnCollision(player_);
		}
	}

#pragma endregion

#pragma region 自キャラと敵弾の当たり判定
	// プレイヤーが生きている時だけ判定
	if (!player_->IsDead()) {

		AABB playerAABB = player_->GetAABB();

		// 発生しているすべての敵弾と判定
		for (Bullet* bullet : enemyBullets_) {
			// すでに消滅フラグが立っている弾は無視
			if (bullet->IsDead())
				continue;

			AABB bulletAABB = bullet->GetAABB();

			if (IsCollision(playerAABB, bulletAABB)) {

				player_->OnCollision(bullet);

				bullet->OnCollision();
			}
		}
	}
#pragma endregion

#pragma region 自キャラの弾と敵の当たり判定

	for (Bullet* bullet : playerBullets_) {
		if (bullet->IsDead()) {
			continue;
		}

		AABB bulletAABB = bullet->GetAABB();

		for (Enemy* enemy : enemies_) {
			if (enemy->IsCollisionDisabled() || enemy->IsDefeated()) {
				continue;
			}

			AABB enemyAABB = enemy->GetAABB();

			if (IsCollision(bulletAABB, enemyAABB)) {
				enemy->OnCollision(bullet);
				bullet->OnCollision();
				break;
			}
		}
	}

#pragma endregion


}

void GameScene::ChangePhase() {

	switch (phase_) {

	case Phase::kPlay:

		// 敵が全滅したらクリア
		if (isClearSlow_ && clearTimer_ >= kClearSlowDuration) {
			phase_ = Phase::kFadeOut;
			result = GameResult::Clear;
			Audio::GetInstance()->StopWave(voiceHandle);
			if (fade_) {
				fade_->Start(Fade::Status::FadeOut, 0.25f, {1.0f, 1.0f, 1.0f});
			}
		} else if (player_->GetBehavior() == Player::Behavior::kDeath) {
			CController_->ClearTarget(); // カメラをその場に固定
			phase_ = Phase::kDeath;
		}

		break;
	case Phase::kDeath:

		if (player_->IsDead()) {

			phase_ = Phase::kFadeOut;
			result = GameResult::GameOver;
			Audio::GetInstance()->StopWave(voiceHandle);
			if (fade_) {
				fade_->Start(Fade::Status::FadeOut, 1.0f);
			}
		}
		break;
	}
}

void GameScene::CreateHitEffect(const Vector3& position) {

	HitEffect* newHitEffect = HitEffect::Create(position);
	hitEffects_.push_back(newHitEffect);
}

void GameScene::CreateDeathParticles(const KamataEngine::Vector3& position) {

	DeathParticles* newParticles = new DeathParticles();
	newParticles->Initialize(ModelManager::GetInstance()->GetModel("deathParticle", true), &camera_, position);
	deathParticles_.push_back(newParticles);
}

GameScene::~GameScene() {

	for (int i = 0; i < 10; i++) {
		delete numbersSprite[i];
	}

	for (int i = 0; i < 4; i++) {
		delete countDownSprite[i];
	}

	delete remainingNumberSprite;
	delete conditionsSprite;
	delete operateSprite;
	delete arrowSprite_;

	delete player_;

	for (DeathParticles* particles : deathParticles_) {
		delete particles;
	}
	deathParticles_.clear();

	for (HitEffect* hitEffect : hitEffects_) {
		delete hitEffect;
	}
	hitEffects_.clear();

	for (std::vector<WorldTransform*>& worldTransformBlockLine : worldTransformBlocks_) {
		for (WorldTransform* worldTransformBlock : worldTransformBlockLine) {
			delete worldTransformBlock;
		}
	}
	worldTransformBlocks_.clear();

	delete debugCamera_;
	delete skydome_;

	delete mapChipField_;

	for (Enemy* enemy : enemies_) {
		delete enemy;
	}
	enemies_.clear();

	for (Bullet* bullet : enemyBullets_) {
		delete bullet;
	}
	enemyBullets_.clear();

	for (Bullet* bullet : playerBullets_) {
		delete bullet;
	}
	playerBullets_.clear();

	delete fade_;
	delete CController_;
}

void GameScene::SpawnEnemies(const std::vector<EnemySpawnData>& spawnDatas) {

	Model* modeEnemyBullet = ModelManager::GetInstance()->GetModel("enemyBullet");
	Model* modeChargeEnemy = ModelManager::GetInstance()->GetModel("chargeEnemy", true);
	Model* modeShotEnemy = ModelManager::GetInstance()->GetModel("shotEnemy", true);

	for (const auto& data : spawnDatas) {
		Enemy* newEnemy = Enemy::Create(data.type, modeEnemyBullet, &enemyBullets_, modeChargeEnemy, modeShotEnemy);
		if (!newEnemy) {
			continue;
		}

		Vector3 enemyPosition = mapChipField_->GetMapChipPositionByIndex(data.x, data.y + 1);
		newEnemy->SetMapChipField(mapChipField_);
		newEnemy->SetGameScene(this);
		newEnemy->Initialize(&camera_, enemyPosition);
		enemies_.push_back(newEnemy);
	}
}

void GameScene::UpdateEnemyArrow() {
	// 敵がいない、プレイヤーが死亡している場合は処理しない
	if (enemies_.empty() || player_->IsDead()) {
		return;
	}

	const Vector3& playerPosition = player_->GetWorldPosition();
	Enemy* closestEnemy = nullptr;
	float minDistanceSq = (std::numeric_limits<float>::max)();

	// 1. 最も近い敵を探す（距離の2乗で比較して計算を軽量化）
	for (Enemy* enemy : enemies_) {
		if (enemy->IsDead())
			continue;

		Vector3 enemyPosition = enemy->GetWorldPosition();
		float dx = enemyPosition.x - playerPosition.x;
		float dy = enemyPosition.y - playerPosition.y;

		float distSq = (dx * dx) + (dy * dy);
		if (distSq < minDistanceSq) {
			minDistanceSq = distSq;
			closestEnemy = enemy;
		}
	}

	if (!closestEnemy) {
		return;
	}

	// 2. プレイヤーから最寄りの敵への方向
	Vector3 enemyPosition = closestEnemy->GetWorldPosition();
	float diffX = enemyPosition.x - playerPosition.x;
	float diffY = enemyPosition.y - playerPosition.y;

	// 3. 角度の計算
	float angle = std::atan2(-diffY, diffX);

	// 4. 画像の補正
	float baseOffset = std::numbers::pi_v<float> / 2.0f;
	float finalAngle = angle - baseOffset;

	// 3. プレイヤーの頭上の3D座標を設定
	Vector3 arrowWorldPos = playerPosition;
	arrowWorldPos.y += 1.2f;

	Matrix4x4 matViewProjection = camera_.matView * camera_.matProjection;
	Matrix4x4 matViewport = MakeViewportMatrix(0, 0, WinApp::kWindowWidth, WinApp::kWindowHeight, 0.0f, 1.0f);
	Matrix4x4 matVPV = matViewProjection * matViewport;
	Vector3 screenPos = Transform(arrowWorldPos, matVPV);

	if (arrowSprite_) {
		// 回転角を設定
		arrowSprite_->SetRotation(finalAngle);
		arrowSprite_->SetPosition({screenPos.x, screenPos.y});
	}
}

void GameScene::NumbersDraw(Sprite* sprite[], int number, const Vector2& position) {

	std::string numStr = std::to_string(number);

	float digitWidth = 35.0f; // 数字1つ分の幅

	// 総幅を計算して描画開始Xを中央に寄せる
	float totalWidth = numStr.size() * digitWidth;
	float startX = position.x - totalWidth / 2.0f;

	// 各桁を描画
	for (char c : numStr) {
		int digit = c - '0'; // 0～9
		if (digit >= 0 && digit <= 9) {

			sprite[digit]->SetPosition({startX, position.y});
			sprite[digit]->Draw();
		}
		startX += digitWidth; // 次の桁に移動
	}
}
