#pragma once

constexpr uint64 BUFFER_SIZE{ 2048ull };
constexpr uint32 ADDR_SIZE{ sizeof(SOCKADDR_IN) + 16u };
constexpr uint64 MAX_PACKET_SIZE{ 200 };

enum class ObjectType : uint8
{
	None = 0,
	Session,
	Player,
	Room,
	Item,
	END,
};

enum class IOState : uint8
{
	NONE,
	CONNECT,
	INGAME,
	DISCONNECT
};
