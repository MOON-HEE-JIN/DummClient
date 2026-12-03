#pragma once


enum class LoginPhase
{
	Ready,
	AuthSent,
	Authenticated,
	Connected,
	Temp001Sent,
	Temp001Received,
	Temp002Sent,
	Temp002Received,
	Complete,
	Failed,
};

enum ESTATE
{
	IDEL,
	MOVE_START,
	MOVE_ING,
	MOVE_STOP,
};