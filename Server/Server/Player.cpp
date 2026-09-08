#include "pch.h"
#include "Player.h"
#include "Room.h"

void Player::Init(const std::shared_ptr<Room>& room, const SessionPtr session, const uint32 id)
{
	// 초기화
	Clear();

	if (nullptr != room)
	{
		_room = room;
	}
	else
	{
		// todo: 예외 처리
		std::println("Error: Player::Init called with nullptr room");

	}

	if (nullptr != session)
	{
		_ownerSession = session;
	}
	else
	{
		// todo: 예외 처리
		std::println("Error: Player::Init called with nullptr session");

	}

	_objectId = id;
	
	// 캐릭터 배치
	ChangePlayerType(Common::PlayerType::LobbyPlayer);
}

void Player::Clear()
{
	_position = {};
	_direction = {};
	_animationState = 0;
	_ready = false;
	_inventory.fill(0);
	_status = {};
	_isUsedRepentance = false;
	_objectId = 0;
	_objectType = ObjectType::Player;
}

void Player::ChangePlayerType(const Common::PlayerType type, const bool clear)
{
	if (clear)
	{
		Clear();
	}

	_playerType = type;
	_status.Init(type);

	// 총과 망치는 기본 지급
	if (Common::PlayerType::Player == type)
	{
		_inventory[static_cast<size_t>(Common::ItemType::Pistol)] = 1;
		_inventory[static_cast<size_t>(Common::ItemType::Hammer)] = 1;

		// temp
		_position.x = (rand() % 201) - 100;
		_position.y = (rand() % 201) - 100;
	}
	// 로비 상태로 변경 시 위치 초기화
	else if (Common::PlayerType::LobbyPlayer == type)
	{
		_position = Common::PlayerConstants::LobbyPos;
	}
}

bool Player::TryConsumeItem(const Common::ItemType item_type)
{
	// 예외 처리
	if (item_type <= Common::ItemType::None || item_type >= Common::ItemType::End)
	{
		return false;
	}
	
	int item_delta{ -1 };
	float stamina_delta{ -Common::ItemConstants::Stamina[static_cast<size_t>(item_type)] };

	// 아이템 개수 확인

	// 비소모성 아이템 
	if (Common::ItemType::Pistol == item_type ||
		Common::ItemType::Hammer == item_type)
	{
		item_delta = 0;
	}
	// 소모성 아이템
	else
	{
		if (0 == _inventory[static_cast<size_t>(item_type)])
		{
			return false;
		}
	}

	// 스테미나 확인
	if (_status.stamina + stamina_delta < -std::numeric_limits<float>::epsilon())
	{
		return false;
	}

	// 기타 조건 확인



	// 여기까지 왔으면 아이템 사용 가능
	// 아이템 사용 처리
	// 주의! 효과 적용은 별개임.
	_inventory[static_cast<size_t>(item_type)] += item_delta;
	_status.stamina += stamina_delta;

	return true;
}

void Player::ApplyItemEffect(const Common::CSUseItem packet, const PlayerPtr target)
{
	// 예외처리
	auto room{ _room.lock() };
	if (nullptr == room)
	{
		return;
	}

	// 아이템 사용 패킷을 본인 및 다른 플레이어에게 전달.
	auto my_id{ _objectId };

	// 다른 플레이어에게 전달하는 아이템 사용 패킷
	Common::SCUseItem use_item_packet_other{
		my_id,
		packet.targetID,
		packet.itemType,
	};
	room->Broadcast(use_item_packet_other, my_id);

	// 사용자 플레이어에게 전달하는 아이템 사용 패킷
	Common::SCUseItem use_item_packet_self{
		my_id,
		packet.targetID,
		packet.itemType,
	};

	// todo: weakptr
	_ownerSession->DoSend(use_item_packet_self);

	// 아이템 효과 적용 및 사용 효과 패킷 전달
	switch (packet.itemType)
	{
		case Common::ItemType::Pistol:
		{
			if (nullptr != target)
			{
				target->TakeDamage(_status.attack);
			}

			const auto& target_status{ target->GetStatus() };
			auto target_id{ target->_objectId };
			target->BroadcastStatusUpdate();

		}
		break;

		case Common::ItemType::Hammer:
		{
			// 망치로 문 부수기
		}
		break;

		case Common::ItemType::Helmet:
		{
			_status.armor += Common::ItemConstants::HelmetValue;
			
		}
		break;

		case Common::ItemType::Meat:
		{
			_status.hp += Common::ItemConstants::MeatValue;
		}
		break;

		case Common::ItemType::Whiskey:
		{
			_status.stamina += Common::ItemConstants::WhiskeyValue;
		}
		break;

		case Common::ItemType::EnhancePower:
		{
			// 매 턴마다 총알 1 제공
			
		}
		break;

		case Common::ItemType::Letter:
		{
			// 무작위 미션 추가
			
		}
		break;

		case Common::ItemType::Wheel:
		{
			// 이동속도 증가 ( 클라이언트에서 처리 ) 
			
		}
		break;

	default:
		break;
	}

	// 스탯 업데이트 패킷 전달
	BroadcastStatusUpdate();

}

void Player::TakeDamage(const float damage)
{
	_status.hp -= damage;
	auto my_id{ _objectId };

	// 체력이 0이 되었을떄 유령 플레이어 생성
	if (_status.hp <= std::numeric_limits<float>::epsilon())
	{
		auto room{ _room.lock() };
		if (nullptr == room)
		{
			return;
		}

		ChangePlayerType(Common::PlayerType::Ghost, false);
		
		// 게임 종료 조건 확인
		if (room->TryGameEnd())
		{
			return;
		}
		
		// 기존 플레이어 제거 패킷 전송
		Common::SCDespawnPlayer despawn_packet{ my_id };
		room->Broadcast(despawn_packet);

		// 새로이 유령 플레이어 생성 패킷 전송
		Common::SCSpawnPlayer spawn_packet{
			my_id,
			_position,
			_direction,
			_playerType
		};

#ifdef DEBUG
		std::println("Player {} has become a ghost", my_id);
		std::println("Player Type: {}", static_cast<int>(_playerType));

#endif // DEBUG

		room->Broadcast(spawn_packet);
	}
}

void Player::InteractVault()
{
	// 금고 사용효과 2
	// 조건 검사
	if (_status.gold >= Common::MapConstants::VaultGoldCost &&
		_status.stamina >= Common::MapConstants::VaultStaminaCost)
	{
		// 금고 사용
		_status.gold -= Common::MapConstants::VaultGoldCost;
		_status.stamina -= Common::MapConstants::VaultStaminaCost;

		// 2분 후 25골드 지급
		if (auto room{ _room.lock() }; nullptr != room)
		{
			// 2분(120초) 후 골드 지급하는 지연 작업 생성
			Job delayedJob{
				[this]()
				{
					_status.gold += Common::MapConstants::VaultRewardGold;
#ifdef DEBUG
					std::println("Player {} received {} gold from the vault.", _objectId, Common::MapConstants::VaultRewardGold);
#endif // DEBUG
				}
			};
			room->UsedGoldForPodium(Common::MapConstants::VaultRewardGold);
			room->PushDelayedJob(delayedJob, Common::MapConstants::VaultRewardTime); // 120초 = 2분
		}

		BroadcastStatusUpdate();
	}
	else
	{
#ifdef DEBUG
		std::println("Player {} did not receive gold from the vault.", _objectId);
#endif // DEBUG
	}
}

void Player::InteractPodium()
{
	if (_status.stamina >= Common::MapConstants::PodiumStaminaCost &&
		false == _isUsedRepentance)
	{
		_status.stamina -= Common::MapConstants::PodiumStaminaCost;
		_isUsedRepentance = true;
		
		float gold{};
		if (auto room{ _room.lock() }; nullptr != room)
		{
			gold = room->GetPodiumGold();
			_status.gold += gold;
		}

#ifdef DEBUG
		std::println("Player {} received {} gold from the podium.", _objectId, gold);
#endif // DEBUG

		BroadcastStatusUpdate();
	}
	else
	{
#ifdef DEBUG
		std::println("Player {} did not receive gold from the podium.", _objectId);
#endif // DEBUG
	}
}

void Player::InteractBarTable()
{
	// 바 테이블 사용효과
	// 조건 검사
	if (_status.gold >= Common::MapConstants::BarTableGoldCost)
	{
		// 바 테이블 사용
		_status.gold -= Common::MapConstants::BarTableGoldCost;
		_status.bullet += Common::MapConstants::BarTableRewardBullet;
		_status.stamina += Common::MapConstants::BarTableRewardStamina;

		if (auto room{ _room.lock() }; nullptr != room)
		{
			room->UsedGoldForPodium(Common::MapConstants::BarTableGoldCost);
		}

#ifdef DEBUG
		std::println("Player {} received {} bullet from the bartable.", _objectId, Common::MapConstants::BarTableRewardStamina);
#endif // DEBUG

		BroadcastStatusUpdate();
	}
	else
	{
#ifdef DEBUG
		std::println("Player {} did not receive bullets from the bar table.", _objectId);
#endif // DEBUG
	}
}

void Player::InteractSignPost()
{
	// 조건 검사 - 골드 및 스테미너 비용 확인
	if (_status.gold >= Common::MapConstants::SignPostGoldCost &&
		_status.stamina >= Common::MapConstants::SignPostStaminaCost)
	{
		// 간판 사용 - 비용 감소
		_status.gold -= Common::MapConstants::SignPostGoldCost;
		_status.stamina -= Common::MapConstants::SignPostStaminaCost;

		// 3가지 무작위 효과 중 1가지 선택
		int random_effect{ rand() % 3 };

		switch (random_effect)
		{
			case 0:
			{
				// 체력 변화 (-10 ~ +10)
				float hp_delta{ (rand() % 21 - 10) * 1.f };
				_status.hp += hp_delta;

#ifdef DEBUG
				std::println("Player {} received hp change: {}.", _objectId, hp_delta);
#endif // DEBUG
			}
			break;

			case 1:
			{
				// 스테미너 변화 (-3 ~ +3)
				float stamina_delta{ (rand() % 7 - 3) * 1.f };
				_status.stamina += stamina_delta;

#ifdef DEBUG
				std::println("Player {} received stamina change: {}.", _objectId, stamina_delta);
#endif // DEBUG
			}
			break;

			case 2:
			{
				// 총알 1발 장전
				_status.bullet += 1;

#ifdef DEBUG
				std::println("Player {} received 1 bullet from the sign post.", _objectId);
#endif // DEBUG
			}
			break;

			default:
				break;
		}

		if (auto room{ _room.lock() }; nullptr != room)
		{
			room->UsedGoldForPodium(Common::MapConstants::SignPostGoldCost);
		}

		BroadcastStatusUpdate();
	}
	else
	{
#ifdef DEBUG
		std::println("Player {} did not use the sign post.", _objectId);
#endif // DEBUG
	}
}

void Player::BroadcastStatusUpdate()
{
	Common::SCStatusUpdate status_update_packet{
		_objectId,
		_status.hp,
		_status.stamina,
		_status.bullet,
		_status.gold,
		_status.armor
	};
	if (auto room{ _room.lock() }; nullptr != room)
	{
		room->Broadcast(status_update_packet);
	}
}

void Player::HandleMove(const Common::CSMovePlayer& packet)
{
	_position = packet.pos;
	_direction = packet.dir;
	_animationState = packet.state;
	
	auto my_id{ _objectId };

	Common::SCMovePlayer move_object_packet{
		my_id,
		_position,
		_direction,
		_animationState
	};

	if (auto room{ _room.lock() }; nullptr != room)
	{
		room->Broadcast(move_object_packet, my_id);
	}
}

void Player::HandlePickItem(const Common::CSPickItem& packet)
{
	// todo: 검증
	++_inventory[static_cast<size_t>(packet.itemType)];

	// std::println("Player {} picked up item {}, new count: {}", _ownerSession->GetSessionID(), static_cast<int>(packet.itemType), _inventory[static_cast<size_t>(packet.itemType)]);
}

void Player::HandleInteractMapObject(const Common::CSInteractMapObject& packet)
{
	std::println("Player {} interacted with map object {}.", _objectId, static_cast<int>(packet.objectType));
	switch (packet.objectType)
	{
		case Common::MapObjectType::BankVault:
		{
			// 금고 상호작용 처리
			std::println("Player {} is interacting with the Bank Vault.", _objectId);
			InteractVault();
		}
		break;
		case Common::MapObjectType::ChurchOldPodium:
		{
			// 교회 구식 연단 상호작용 처리
			std::println("Player {} is interacting with the Church Old Podium.", _objectId);
			InteractPodium();
		}
		break;
		case Common::MapObjectType::BarTable:
		{
			// 바 테이블 상호작용 처리
			std::println("Player {} is interacting with the Bar Table.", _objectId);
			InteractBarTable();
		}
		break;
		case Common::MapObjectType::StationSignPost:
		{
			// 역 간판 상호작용 처리
			std::println("Player {} is interacting with the Station Sign Post.", _objectId);
			InteractSignPost();
		}
		break;
	default:
		break;
	}

}

int Player::GetItemCount(const Common::ItemType item_type) const
{
	if (item_type <= Common::ItemType::None || item_type >= Common::ItemType::End)
	{
		return 0;
	}
	return _inventory[static_cast<size_t>(item_type)];
}

void Player::RemoveFromRoom()
{
	auto room{ _room.lock() };
	if (nullptr != room)
	{
		room->RemovePlayer(GetObjectId());
	}
}