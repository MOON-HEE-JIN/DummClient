#include "CPacketProc.h"
#include "Stub/GameClient.EnumDef.g.h"
#include "Log/CLog.h"
#include "CDummy/DummyDef.h"
#include "CDummy/CDummyManager.h"
#include "CUtill/CUtill.h"


int CPacketProc::DO_LOGIN_AUTHCODE(CClient* pTarget, CPacket& pReqPacket)
{
	Rpc::GameClient::st_STC_AuthCode res{};
	pReqPacket >> res;
	pTarget->AdvanceLogin(LoginPhase::AuthSent, LoginPhase::Authenticated, res.ret);
	return res.ret;
}

int CPacketProc::DO_GAME_LOOPBACK(CClient* pTarget, CPacket& pReqPacket)
{
	Rpc::GameClient::st_STC_LoopBack res;
	pReqPacket >> res;

	if (res.ret != 0)
		pTarget->SetRecvLoopBack(-1);
	else
		pTarget->SetRecvLoopBack(res.data);

	return 0;
}

int CPacketProc::DO_ERROR_PACKET(CClient* pTarget, CPacket& pReqPacket)
{
	return 0;
}
int CPacketProc::DO_ERROR_RESULT(CClient* pTarget, int ret, int type)
{

	return 0;
}

int CPacketProc::DO_GAME_CHANGEZONE(CClient* pTarget, CPacket& pReqPacket)
{
	Rpc::GameClient::st_STC_ChangeZone res;
	pReqPacket >> res;

	if (res.ret != 0)
	{
		g_LogDummy.ELog("ERROR Change Zone Result ret : %d", res.ret);
		return 0;
	}

	if(res.zone == 0)
	{
		return 0;
	}

	pTarget->SetChangeZone(res.channel, res.zone);
	pTarget->SpawnPos(res.spawn);
	return 0;
}

int CPacketProc::DO_LOGIN_CONNECTINFO(CClient* pTarget, CPacket& pReqPacket)
{
	Rpc::GameClient::st_STC_ConnectInfo res;
	pReqPacket >> res;

	if (!pTarget->AdvanceLogin(LoginPhase::Authenticated, LoginPhase::Connected, 0))
		return 0;
	pTarget->ConnectServerLoginThread(res.info.ID);

	g_DummyManager.AddDummyClient(pTarget);

	return 0;
}

int CPacketProc::DO_LOGIN_TEMP_001(CClient* pTarget, CPacket& pReqPacket)
{
	Rpc::GameClient::st_STC_Temp001 res{};
	pReqPacket >> res;
	pTarget->AdvanceLogin(LoginPhase::Temp001Sent, LoginPhase::Temp001Received, res.ret);
	return res.ret;
}

int CPacketProc::DO_LOGIN_TEMP_002(CClient* pTarget, CPacket& pReqPacket)
{
	Rpc::GameClient::st_STC_Temp002 res{};
	pReqPacket >> res;
	pTarget->AdvanceLogin(LoginPhase::Temp002Sent, LoginPhase::Temp002Received, res.ret);
	return res.ret;
}

int CPacketProc::DO_LOGIN_COMPLETE_LOGIN(CClient* pTarget, CPacket& pReqPacket)
{
	Rpc::GameClient::st_STC_Complete_Login res{};
	pReqPacket >> res;
	pTarget->AdvanceLogin(LoginPhase::Temp002Received, LoginPhase::Complete, res.ret);
	return res.ret;
}

int CPacketProc::DO_LOGIN_SPAWN_ZONE(CClient* pTarget, CPacket& pReqPacket)
{
	Rpc::GameClient::st_STC_SpawnZone res{};
	pReqPacket >> res;
	pTarget->SetSpawnZoneResult(res.ret);
	if (res.ret != 0)
		g_LogDummy.ELog("SPAWN_ZONE failed client[%d] channel[%d] zone[%d] ret[%d]",
			pTarget->GetID(), pTarget->GetDefaultChannel(), pTarget->GetDeafultZoneID(), res.ret);
	return res.ret;
}

int CPacketProc::DO_GAME_MOVESTART(CClient* pTarget, CPacket& pReqPacket)
{
	Rpc::GameClient::st_STC_MoveStart res;
	pReqPacket >> res;
	pTarget->SetMoveStartResult(res.ret);

	if (res.ret != 0)
	{
		g_LogDummy.ELog("MOVE_START_ERROR rst : %d  sPos[%f,%f,%f], cPos[%f,%f,%f]", res.ret, res.pos.X, res.pos.Y, res.pos.Z, pTarget->GetPos().X, pTarget->GetPos().Y, pTarget->GetPos().Z);
		pTarget->Arrive(res.pos);
		pTarget->SetState(ESTATE::MOVE_STOP);
		return 0;
	}

	// 서버 위치를 기준으로 보정한 뒤 로컬 이동 시뮬레이션을 시작한다.
	pTarget->Arrive(res.pos);
	pTarget->SetState(ESTATE::MOVE_START);
	return 0;
}

int CPacketProc::DO_GAME_MOVESTOP(CClient* pTarget, CPacket& pReqPacket)
{
	Rpc::GameClient::st_STC_MoveStop res;
	pReqPacket >> res;

	// AOI Broadcast로 받은 다른 Player의 MoveStop은 자신의 Schedule 상태를 바꾸지 않는다.
	if (res.ID != pTarget->GetServerID())
		return 0;

	pTarget->SetMoveStopResult(res.ret);

	if (res.ret != 0)
	{
		g_LogDummy.ELog(
			"MOVE_STOP_ERROR ret[%d] server[%f,%f,%f] client[%f,%f,%f]",
			res.ret,
			res.pos.X,
			res.pos.Y,
			res.pos.Z,
			pTarget->GetPos().X,
			pTarget->GetPos().Y,
			pTarget->GetPos().Z);
		pTarget->Arrive(res.pos);
		pTarget->SetState(ESTATE::MOVE_STOP);
		return 0;
	}

	pTarget->Arrive(res.pos);
	pTarget->SetState(ESTATE::MOVE_STOP);

	return 0;
}

int CPacketProc::DO_GAME_CHANGEINGZONE(CClient* pTarget, CPacket& pReqPacket)
{
	Rpc::GameClient::st_STC_ChangeingZone res;
	pReqPacket >> res;

	int ret = res.ret;
	int type = res.type;
	return 0;
}

int CPacketProc::DO_GAME_TELEPORT(CClient* pTarget, CPacket& pReqPacket)
{
	Rpc::GameClient::st_STC_Teleport res;
	pReqPacket >> res;

	if (res.ret == 0)
	{
		const st_Schedule* pSchedule = pTarget->GetWorkSchedule();
		if (pSchedule == nullptr)
			return 0;
		if (pSchedule->GetType() != ESCHEDULE_TYPE::SCHEDULE_TYPE_TELEPORT
			&& pSchedule->GetType() != ESCHEDULE_TYPE::SCHEDULE_TYPE_MAIN_WORLD_TELEPORT
			&& pSchedule->GetType() != ESCHEDULE_TYPE::SCHEDULE_TYPE_MAIN_WORLD_MOVE_AOI)
			return 0;

		// 요청값 대신 서버 응답 위치를 사용해 이후 이동 오차가 누적되지 않게 한다.
		pTarget->Arrive(res.pos);
		pTarget->SetTeleportResult(0);
	}
	else
	{
		// 서버가 성공 응답 뒤 bool true를 오류 코드 1로 재전송하는 경우 중복 응답을 무시한다.
		if (pTarget->GetTeleportResult() == 0)
			return 0;

		pTarget->SetTeleportResult(res.ret);
		g_LogDummy.ELog("TELEPORT_ERROR Client[%d] ret : %d", pTarget->GetID(), res.ret);
	}
	return 0;
}

int CPacketProc::DO_GAME_AOI_IN_PLAYER(CClient* pTarget, CPacket& pReqPacket)
{
	Rpc::GameClient::st_STC_AoiInPlayer res;
	pReqPacket >> res;
	pTarget->AddVisiblePlayer(res.info.ID);
	pTarget->AddAoiInEntityCount(1);
	return 0;
}

int CPacketProc::DO_GAME_AOI_IN_PLAYERS(CClient* pTarget, CPacket& pReqPacket)
{
	Rpc::GameClient::st_STC_AoiInPlayers res;
	pReqPacket >> res;

	if (res.Loop1 < 0 || res.Loop1 > 50)
	{
		g_LogDummy.ELog("AOI_IN_PLAYERS Invalid Count : %d", res.Loop1);
		return 0;
	}

	for (int i = 0; i < res.Loop1; ++i)
		pTarget->AddVisiblePlayer(res.info[i].ID);
	pTarget->AddAoiInEntityCount(res.Loop1);

	return 0;
}

int CPacketProc::DO_GAME_AOI_OUT_PLAYER(CClient* pTarget, CPacket& pReqPacket)
{
	Rpc::GameClient::st_STC_AoiOutPlayer res;
	pReqPacket >> res;
	pTarget->RemoveVisiblePlayer(res.ID);
	pTarget->AddAoiOutEntityCount(1);
	return 0;
}

int CPacketProc::DO_GAME_AOI_OUT_PLAYERS(CClient* pTarget, CPacket& pReqPacket)
{
	Rpc::GameClient::st_STC_AoiOutPlayers res;
	pReqPacket >> res;

	if (res.Loop1 < 0 || res.Loop1 > 50)
	{
		g_LogDummy.ELog("AOI_OUT_PLAYERS Invalid Count : %d", res.Loop1);
		return 0;
	}

	for (int i = 0; i < res.Loop1; ++i)
		pTarget->RemoveVisiblePlayer(res.info[i].ID);
	pTarget->AddAoiOutEntityCount(res.Loop1);

	return 0;
}

int CPacketProc::DO_GAME_OTHERMOVESTART(CClient* pTarget, CPacket& pReqPacket)
{
	Rpc::GameClient::st_STC_OtherMoveStart res;
	pReqPacket >> res;
	pTarget->AddVisiblePlayer(res.ID);
	pTarget->AddOtherMoveStartCount();
	return 0;
}

int CPacketProc::DO_GAME_AOI_IN_PLAYERS_MOVE(CClient* pTarget, CPacket& pReqPacket)
{
	Rpc::GameClient::st_STC_AoiInPlayerMoves res;
	pReqPacket >> res;

	if (res.Loop1 < 0 || res.Loop1 > 50)
	{
		g_LogDummy.ELog("AOI_IN_PLAYERS_MOVE Invalid Count : %d", res.Loop1);
		return 0;
	}

	for (int i = 0; i < res.Loop1; ++i)
		pTarget->AddVisiblePlayer(res.move[i].ID);
	pTarget->AddAoiMoveEntityCount(res.Loop1);

	return 0;
}

