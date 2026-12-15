#pragma once

#include <cstdint>
#include <string>

using UID = uint32_t;

class Resouce {
public:
	enum class Type{Texture,Mesh,Model,UnKnown};

	Resouce(UID uid, Type type): uid(uid), type(type){}

};