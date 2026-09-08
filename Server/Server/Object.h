#pragma once

#include "CommonEnum.h"
#include "BasicStruct.h"


class Object
{
	// --
	// initalize
	// --
public:
	Object() = default;
	virtual ~Object() = default;

	// --
	// getter and setter 
	// --
public:

	// object id
	uint32 GetObjectId() const { return _objectId; }
	void SetObjectId(const uint32 id) { _objectId = id; }

	// type
	ObjectType GetType() const { return _objectType; }
	void SetType(const ObjectType type) { _objectType = type; }


protected:
	uint32 _objectId{};
	Vec3f _position{};
	ObjectType _objectType{ ObjectType::None };
};		
