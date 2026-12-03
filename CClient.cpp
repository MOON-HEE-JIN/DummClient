#include "CClient.h"
#include "Http/CHttpClient.h"
#include "Stub/GameClient.PacketEnumDef.g.h"
#include "CPacketProc.h"
#include "CUtill/CUtill.h"
#include "CDummy/CDummy.h"
#include "CDummy/DummyDef.h"
#include "Log/CLog.h"
#include "CDummy/CDummyManager.h"
#include "./NetWork/CNetWork.h"

#include "Test/TSchedule_PlaceMainworld.h"
#include "Test/TSchedule_MainWorldMoveAoi.h"
#include "Test/TSchedule_MonitorAoiTile.h"
static CPacketProc g_cPacketProc;

CClient::CClient(int Dummyid, int id)
{
	m_iManagementDummyID = Dummyid;
	m_iID = id;
	const std::string suffix = std::to_string(m_iID);
	m_authRequest.ID.comment = "dummy_ID_" + suffix;
	m_authRequest.Password.comment = "dummy_pw_" + suffix;
	m_authRequest.ID.length = static_cast<short>(m_authRequest.ID.comment.size());
	m_authRequest.Password.length = static_cast<short>(m_authRequest.Password.comment.size());
#if !defined(__LOGIN_SERVER__)
	m_authRequest.token = static_cast<long long>(id) + 1;
#endif

	m_iServerID = 0;
	m_iDefaultZoneID = 0;
	m_iDefaultChannel = 0;
	m_iZoneID = 0;
	m_iChannel = 0;

	m_pSchedule = nullptr;
	m_iWorkScheduleLoop = 0;
	m_iWorkScheduleRogress = 0;
	m_pWorkSchedule = nullptr;

	m_iSendDelay = CUtil::Random(5, 10) * 100;
	m_iSendTime = 0;

	m_iCompleteScheduleCount.store(0);
	m_dLatencyTime.store(0);

	m_fMoveSpeed = 5.0f;
	m_stPos = { 0.0f, 0.0f, 0.0f };
	m_ddRecvLoopData = -1;
	m_iTeleportResult = -1;
	m_iMoveStartResult = -1;
	m_iMoveStopResult = -1;
	m_iAoiInTransitionCount = 0;
	m_iAoiOutTransitionCount = 0;
	m_iAoiInEntityCount = 0;
	m_iAoiOutEntityCount = 0;
	m_iOtherMoveStartCount = 0;
	m_iAoiMoveEntityCount = 0;

	m_eState = ESTATE::IDEL;
	
}

CClient::~CClient()
{
	delete m_pWorkSchedule;
	m_pWorkSchedule = nullptr;
}

void CClient::OnRecv(int type, CPacket& cPacket, LONGLONG recvtime)
{
	const LONGLONG sendtime = PopSendTime(type);

	m_queue.Push(RECV_JOB(type, std::move(cPacket)));
	
	if (sendtime == -1)
		return;

	const double time = static_cast<double>(recvtime - sendtime) * 1000.0
		/ static_cast<double>(freq.QuadPart); // ms
	m_dLatencyTime.store(time);
}

bool CClient::ConnectDummy(const char* ip, unsigned short port)
{
#if defined(__LOGIN_SERVER__)
	if (m_authRequest.token == 0)
	{
		static const CHttpClient http;
		if (!http.DummyLogin(m_authRequest.ID.comment, m_authRequest.Password.comment, m_authRequest.token))
			return false;
	}
#endif

	const int ret = Connect(ip, port, (HANDLE)GetCICPPort());
	if (ret != 0)
	{
		g_LogDummy.ELog("ERROR Connect Client[%d] WSA[%d]", m_iID, ret);
		return false;
	}

	return true;
}

void CClient::SendLoginRequest(LoginPhase request)
{
	using namespace Rpc::GameClient;
	CPacket packet;
	switch (request)
	{
	case LoginPhase::AuthSent:
		if (m_loginPhase != LoginPhase::Ready) return;
		packet << m_authRequest;
		break;
	case LoginPhase::Temp001Sent:
	{
		if (m_loginPhase != LoginPhase::Connected) return;
		st_CTS_Temp001 req{};
		packet << req;
		break;
	}
	case LoginPhase::Temp002Sent:
	{
		if (m_loginPhase != LoginPhase::Temp001Received) return;
		st_CTS_Temp002 req{};
		packet << req;
		break;
	}
	default:
		return;
	}
	m_loginPhase = request;
	SendPacket(&packet);
}

bool CClient::AdvanceLogin(LoginPhase expected, LoginPhase next, int result)
{
	if (m_loginPhase != expected)
		return false;
	if (result != 0)
	{
		g_LogDummy.ELog("Login failed client[%d] phase[%d] ret[%d]", m_iID, static_cast<int>(expected), result);
		m_loginPhase = LoginPhase::Failed;
		return false;
	}
	m_loginPhase = next;
	return true;
}

void CClient::ReConnect()
{
	CDummy* pDummy = g_DummyManager.GetDummy(m_iManagementDummyID);
	if (pDummy == nullptr)
		return;

	ConnectDummy(pDummy->GetIP(), pDummy->GetPort());
}

void CClient::Init(int channel, int zone, CSchedule* pSchedule)
{
	m_iDefaultChannel = channel;
	m_iDefaultZoneID = zone;
	SetSchedule(pSchedule);
}

void CClient::SetSchedule(CSchedule* pSchedule)
{
	m_pSchedule = pSchedule;
	m_iWorkScheduleRogress = 0;

	if (m_pWorkSchedule != nullptr)
		delete m_pWorkSchedule;

	m_pWorkSchedule = nullptr;

	SetFirstSchedule();
}

int CClient::GetScheduleType()
{
	if (m_pSchedule == nullptr)
		return 0;
	return m_pSchedule->GetType();
}

void CClient::SetWorkSchedule(st_Schedule* pSchedule)
{
	if (pSchedule == nullptr)
	{
		if (m_pWorkSchedule != nullptr)
			delete m_pWorkSchedule;
		m_pWorkSchedule = nullptr;
		return;
	}

	// 기존 스케쥴 제거
	if (m_pWorkSchedule != nullptr)
		delete m_pWorkSchedule;

	m_pWorkSchedule = pSchedule;
	m_pWorkSchedule->DoInitRunSchedule(this);
}

void CClient::CheckSchedule()
{
	if (m_pWorkSchedule == nullptr)
		return;

	if (!m_pWorkSchedule->DoSchedule(this))
		return;

	NextSchedule();
}

void CClient::SetFirstSchedule()
{
	if (m_pSchedule == nullptr || m_pSchedule->GetSize() <= 0)
		return;

	StartCurrentSchedule();
}

void CClient::NextSchedule()
{
	if (m_pSchedule == nullptr)
		return;

	AddCompleteScheduleCount();
	
	m_iWorkScheduleRogress++;

	if (m_iWorkScheduleRogress >= m_pSchedule->GetSize())
	{
		m_iWorkScheduleLoop++;
		m_iWorkScheduleRogress = m_pSchedule->GetLogicScheduleIndex();
	}
	StartCurrentSchedule();
}

void CClient::StartCurrentSchedule()
{
	switch (m_pSchedule->GetSchedule(m_iWorkScheduleRogress))
	{
	case SCHEDULE_TYPE_AUTH:
	case SCHEDULE_TYPE_CONNECTINFO:
	case SCHEDULE_TYPE_TEMP001:
	case SCHEDULE_TYPE_TEMP002:
	case SCHEDULE_TYPE_LOGIN:
		SetWorkSchedule(new st_Schedule_Login(static_cast<ESCHEDULE_TYPE>(m_pSchedule->GetSchedule(m_iWorkScheduleRogress))));
		break;
	case SCHEDULE_TYPE_LOGIN_CHANGE_ZONE:
		SetWorkSchedule(new st_Schedule_LoginChangeZone());
		break;
	case SCHEDULE_TYPE_CHANGE_ZONE:
		SetWorkSchedule(new st_Schedule_ChangeZone());
		break;
	case SCHEDULE_TYPE_RETURN_ZONE:
		SetWorkSchedule(new st_Schedule_ReturnZone());
		break;
	case SCHEDULE_TYPE_MOVE_START:
		SetWorkSchedule(new st_Schedule_MoveStart());
		break;
	case SCHEDULE_TYPE_LOOPBACK:
		SetWorkSchedule(new st_Schedule_LoopBack());
		break;
	case SCHEDULE_TYPE_TELEPORT:
	{
		st_Schedule_Teleport* pSchedule = new st_Schedule_Teleport();
		
		TSchedule_PlaceMainWorld* pS = dynamic_cast<TSchedule_PlaceMainWorld*>(g_DummyManager.GetSchedule(ESCHEDULE_TEST_TYPE::SCHEDULE_MAIN_WORLD));
		
		if (pS)
			pSchedule->GoalPos = pS->GetStartPos(m_iID);

		SetWorkSchedule(pSchedule);
	}
		break;
	case SCHEDULE_TYPE_MAIN_WORLD_TELEPORT:
	{
		TSchedule_PlaceMainWorld* pS = dynamic_cast<TSchedule_PlaceMainWorld*>(
			g_DummyManager.GetSchedule(ESCHEDULE_TEST_TYPE::SCHEDULE_MAIN_WORLD));
		if (pS == nullptr)
		{
			g_LogDummy.ELog("ERROR MainWorld Schedule Client[%d]", m_iID);
			SetWorkSchedule(nullptr);
			break;
		}

		SetWorkSchedule(new st_Schedule_MainWorldTeleport(pS));
	}
		break;
	case SCHEDULE_TYPE_DELAY:
		SetWorkSchedule(new st_Schedule_Delay());
		break;
	case SCHEDULE_TYPE_MONITOR_AOI_TILE:
	{
		TSchedule_MonitorAoiTile* pS = dynamic_cast<TSchedule_MonitorAoiTile*>(
			g_DummyManager.GetSchedule(ESCHEDULE_TEST_TYPE::SCHEDULE_MONITOR_AOI_TILE));
		if (pS == nullptr)
		{
			g_LogDummy.ELog("ERROR MonitorAoiTile Schedule Client[%d]", m_iID);
			SetWorkSchedule(nullptr);
			break;
		}
		st_Schedule_Teleport* pSchedule = new st_Schedule_Teleport();

		if (pS)
			pSchedule->GoalPos = pS->GetPos(m_iID);

		SetWorkSchedule(pSchedule);
	}
	break;
	case SCHEDULE_TYPE_DISCONNECT:
	{
		SetWorkSchedule(new st_Schedule_DisConnect());
	}
	break;
	case SCHEDULE_TYPE_RECONNECT:
	{
		SetWorkSchedule(new st_Schedule_ReConnect());
	}
	break;
	case SCHEDULE_TYPE_MAIN_WORLD_MOVE_AOI:
	{
		TSchedule_MainWorldMoveAoi* pS = dynamic_cast<TSchedule_MainWorldMoveAoi*>(
			g_DummyManager.GetSchedule(ESCHEDULE_TEST_TYPE::SCHEDULE_MAIN_WORLD_MOVE_AOI));
		if (pS == nullptr)
		{
			g_LogDummy.ELog("ERROR MainWorld Move/AOI Schedule Client[%d]", m_iID);
			SetWorkSchedule(nullptr);
			break;
		}

		SetWorkSchedule(new st_Schedule_MainWorldMoveAoi(pS));
	}
	break;
	default:
	{
		g_LogDummy.ELog("Nullptr Schedule_Type : %d Check : ESCHEDULE_TYPE ", m_pSchedule->GetSchedule(m_iWorkScheduleRogress));
		SetWorkSchedule(nullptr);
	}
		break;
	}
}

void CClient::Clear()
{
	m_spawnStatus = SpawnStatus::Idle;
	m_iServerID = 0;
	m_loginPhase = LoginPhase::Ready;
	m_iTeleportResult = -1;
	m_iMoveStartResult = -1;
	m_iMoveStopResult = -1;
	m_visiblePlayers.clear();
	m_iZoneID = 0;
	m_iChannel = 0;
	ResetAoiTransitionCount();
}

void CClient::SetConsistentTime(int time)
{
	m_iSendDelay = time;
}

void CClient::AddVisiblePlayer(int id)
{
	if (id != m_iServerID)
	{
		if (m_visiblePlayers.insert(id).second)
			++m_iAoiInTransitionCount;
	}
}

void CClient::RemoveVisiblePlayer(int id)
{
	if (m_visiblePlayers.erase(id) > 0)
		++m_iAoiOutTransitionCount;
}

void CClient::ResetAoiTransitionCount()
{
	m_iAoiInTransitionCount = 0;
	m_iAoiOutTransitionCount = 0;
	m_iAoiInEntityCount = 0;
	m_iAoiOutEntityCount = 0;
	m_iOtherMoveStartCount = 0;
	m_iAoiMoveEntityCount = 0;
}

void CClient::Update()
{
	std::vector<RECV_JOB> jobs;
	m_queue.PopVector(jobs);

	for (RECV_JOB& job : jobs)
	{
		const bool spawnReply = m_spawnStatus == SpawnStatus::Pending
			&& job.type == Rpc::GameClient::LOGIN::SPAWN_ZONE
			&& job.cPacket.GetDataSize() == sizeof(Rpc::GameClient::st_STC_SpawnZone);
		if (!GetLogin() || spawnReply)
			g_cPacketProc.DO_LOGIN_Proc(job.type, this, job.cPacket);
		else
			g_cPacketProc.DO_GAME_Proc(job.type, this, job.cPacket);

	}

	const ULONGLONG now = GetTickCount64();
	if (m_iSendTime + static_cast<ULONGLONG>(m_iSendDelay) < now)
	{
		SendPost();
		m_iSendTime = now;
	}

	CheckSchedule();
}
