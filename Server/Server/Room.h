#pragma once

#include "Protocol.h"
#include "Job.h"
#include "Object.h"

enum class RoomState
{
	WAITING,
	LOBBY,
	INGAME,
};

class Room : public std::enable_shared_from_this<Room>
{
	// --
	// job
	// --
public:
	// 밀려있는 job을 실행.
	void Update();
	// jobQueue에 LF로 job을 push
	void PushJob(Job& job);
	// 지연된 job을 push
	void PushDelayedJob(Job& job, const float delayTime);

	// --
	// handler
	// --
public:

	// static
	
	void HandleCreateRoom(const uint32 roomID, const SessionPtr session, const Common::CSCreateRoom& packet);
	void HandleJoinRoom(const SessionPtr session, const Common::CSJoinRoom& packet);
	void HandleReady(const SessionPtr session, const Common::CSReady& packet);
	void HandleStart(const SessionPtr session);
	void HandleUseItem(const SessionPtr session, const Common::CSUseItem& packet);

	// dynamic 

	void HandleChat(const SessionPtr session, const Common::CSChat& packet, const uint8* payload, const uint16 payload_size);


	// --
	// content method
	// --
public:
	void ChangeRoomState(const RoomState state);
	void OnTurnEnded();

	// 맵 오브젝트로 골드 사용 시 헌금함에 골드를 축적함.
	void UsedGoldForPodium(const float gold);

	// 헌금함에 축적된 골드를 가져오고, 축적된 골드는 0으로 초기화함.
	float GetPodiumGold();

	bool TryGameEnd();

	// --
	// object method
	// -- 
public:
	void RemovePlayer(const uint32 playerId) { _players.erase(playerId); }
	// void AddPlayer(const uint32 playerId, const std::shared_ptr<Player>& player) { _players[playerId] = player; }
	size_t GetPlayerCount() const { return _players.size(); }


	// --
	// network method
	// -- 
public:
	template<typename T>
	void Broadcast(const T& packet, const uint32 exclude_id = 0)
	{
		for (const auto& [other_id, other_player] : _players)
		{
			if (other_id == exclude_id)
			{
				continue;
			}
			auto session{ other_player->GetOwnerSession() };
			if (nullptr != session)
			{
				session->DoSend(packet);
			}
		}
	}
	
	// --
	// getter and setter
	// --
public:

	bool HasPassword() const { return _hasPassword; }
	std::string GetPassword() const { return _password; }

	std::string GetName() const { return _name; }

	void SetRoomID(const uint32 roomID) { _roomID = roomID; }


	// --
	// Job Quueue variables
	// --
private:
	std::atomic<bool> _busy{ false };
	concurrency::concurrent_queue<Job> _jobQueue;

	std::priority_queue<DelayedJob> _delayedJobQueue;
	std::mutex _delayedJobMutex;


	// --
	// Content
	// --
private:

	// 현재 방에 있는 플레이어 object_id : player map
	std::unordered_map<uint32, std::shared_ptr<Player>> _players{};
	std::unordered_map<uint32, std::shared_ptr<Object>> _objects{};

	// content info

	uint32 _roomID{};
	std::string _name{};
	bool _hasPassword{ false };
	std::string _password{};
	uint32 _hostID{ 0 };
	uint32 _currentId{ 1 };
	uint8 _currentTurn{ 0 };
	float _podiumGold{ 0.0f };
	

	// constants
	constexpr static float _turnTime{ Common::GameConstants::TurnTime };

	// 임시. 이후 enum으로 변경
	RoomState _state{ RoomState::WAITING };
};