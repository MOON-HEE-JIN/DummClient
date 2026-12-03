#pragma once
#include "NetWork/CSession.h"

#include "GameServerDef.h"
#include "Scheduling/ScheduleDefines.h"
#include "Scheduling/CSchedule.h"
#include "ClientDefines.h"
#include "CUtill/CLockQueue.h"
#include <unordered_set>

struct st_Schedule;

class CClient : public CSession
{
public:
	CClient(int Dummyid, int id);
	~CClient();

	// CSession 에서 상속
	void OnRecv(int type, CPacket& cPacket, LONGLONG recvtime = 0) override;

	void DisConnect()
	{
		CloseSocket();
		Clear();
	}

	bool ConnectDummy(const char* ip, unsigned short port);
	void ReConnect();
	
private:
	int m_iManagementDummyID;		// 관리하는 CDummy ID
	int m_iID;
	Rpc::GameClient::st_CTS_AuthCode m_authRequest{};
	int m_iServerID;
	
	int m_iSendDelay;				// 패킷 전송 지연 시간 (ms)
	ULONGLONG m_iSendTime;			// 패킷 전송 시간 (ms)

	enum class SpawnStatus { Idle, Pending, Accepted, Rejected };
	SpawnStatus m_spawnStatus = SpawnStatus::Idle;
	LoginPhase m_loginPhase = LoginPhase::Ready;
	
	int m_iDefaultZoneID;				// 기본 Zone ID
	int m_iDefaultChannel;				// 기본 Channel
	int m_iZoneID;						// 현재 Zone ID
	int m_iChannel;						// 현재 Channel

	CLockQueue<RECV_JOB> m_queue;
	
	CSchedule* m_pSchedule;				// 현재 스케줄
	int m_iWorkScheduleLoop;
	int m_iWorkScheduleRogress;			// 현재 작업 스케줄 진행도
	st_Schedule* m_pWorkSchedule;		// 현재 작업 스케줄
	std::atomic<int> m_iCompleteScheduleCount;

	std::atomic<double> m_dLatencyTime;
private:
	ESTATE m_eState;
	st_Vector3F m_stPos;
	float m_fMoveSpeed;
	__int64 m_ddRecvLoopData;
	int m_iTeleportResult;
	int m_iMoveStartResult;
	int m_iMoveStopResult;
	std::unordered_set<int> m_visiblePlayers;
	int m_iAoiInTransitionCount;
	int m_iAoiOutTransitionCount;
	int m_iAoiInEntityCount;
	int m_iAoiOutEntityCount;
	int m_iOtherMoveStartCount;
	int m_iAoiMoveEntityCount;

public:
	void Init(int channel, int zone, CSchedule* pSchedule);
	void SetSchedule(CSchedule* pSchedule);
	int GetScheduleType();
private:
	void SetWorkSchedule(st_Schedule* pSchedule);
	void CheckSchedule();
	void SetFirstSchedule();
	void NextSchedule();
	void StartCurrentSchedule();
	
	void Clear();
public:
	void SetChangeZone(int channel, int zoneID) { m_iZoneID = zoneID; m_iChannel = channel; }
	void SetState(ESTATE state) { m_eState = state; }
	void SetRecvLoopBack(__int64 value) { m_ddRecvLoopData = value; }
	void SetConsistentTime(int time);

	void BeginSpawnZone() { m_spawnStatus = SpawnStatus::Pending; }
	void SetSpawnZoneResult(int ret) { m_spawnStatus = ret == 0 ? SpawnStatus::Accepted : SpawnStatus::Rejected; }
	bool SpawnZoneAccepted() const { return m_spawnStatus == SpawnStatus::Accepted; }
	bool GetLogin() const { return m_loginPhase == LoginPhase::Complete; }
	LoginPhase GetLoginPhase() const { return m_loginPhase; }
	void SendLoginRequest(LoginPhase request);
	bool AdvanceLogin(LoginPhase expected, LoginPhase next, int result);
	int GetID() { return m_iID; }
	int GetServerID() { return m_iServerID; }
	int GetDeafultZoneID() { return m_iDefaultZoneID; }
	int GetDefaultChannel() { return m_iDefaultChannel; }
	int GetZoneID() { return m_iZoneID; }
	int GetChannel() { return m_iChannel; }
	double GetLatency() { return m_dLatencyTime.load(); }
	float GetSpeed() { return m_fMoveSpeed; }
	int GetCompleteScheduleCount() { return m_iCompleteScheduleCount.load(); }
	__int64 GetRecvLoopBack() { return m_ddRecvLoopData; }
	const st_Schedule* GetWorkSchedule() { return m_pWorkSchedule; }
	st_Vector3F GetPos() { return m_stPos; }
	ESTATE GetState() { return m_eState; }
	int GetTeleportResult() const { return m_iTeleportResult; }
	int GetMoveStartResult() const { return m_iMoveStartResult; }
	int GetMoveStopResult() const { return m_iMoveStopResult; }
	int GetVisiblePlayerCount() const { return static_cast<int>(m_visiblePlayers.size()); }
	int GetAoiInTransitionCount() const { return m_iAoiInTransitionCount; }
	int GetAoiOutTransitionCount() const { return m_iAoiOutTransitionCount; }
	int GetAoiInEntityCount() const { return m_iAoiInEntityCount; }
	int GetAoiOutEntityCount() const { return m_iAoiOutEntityCount; }
	int GetOtherMoveStartCount() const { return m_iOtherMoveStartCount; }
	int GetAoiMoveEntityCount() const { return m_iAoiMoveEntityCount; }

public:
	void AddCompleteScheduleCount() { m_iCompleteScheduleCount.fetch_add(1); }
	void SpawnPos(st_Vector3F pos) { m_stPos = pos; }
	void AddPos(st_Vector3F pos) { m_stPos += pos; }
	void Arrive(st_Vector3F pos) { m_stPos = pos; }
	void BeginTeleport() { m_iTeleportResult = -1; }
	void SetTeleportResult(int result) { m_iTeleportResult = result; }
	void BeginMove()
	{
		m_iMoveStartResult = -1;
		m_iMoveStopResult = -1;
	}
	void SetMoveStartResult(int result) { m_iMoveStartResult = result; }
	void SetMoveStopResult(int result) { m_iMoveStopResult = result; }
	void AddVisiblePlayer(int id);
	void RemoveVisiblePlayer(int id);
	void ResetAoiTransitionCount();
	void AddAoiInEntityCount(int count) { m_iAoiInEntityCount += count; }
	void AddAoiOutEntityCount(int count) { m_iAoiOutEntityCount += count; }
	void AddOtherMoveStartCount() { ++m_iOtherMoveStartCount; }
	void AddAoiMoveEntityCount(int count) { m_iAoiMoveEntityCount += count; }

public:
	void ConnectServerLoginThread(int id) { m_iServerID = id;};	// 서버 로그인 thread 접속 완
	void Update();
};
