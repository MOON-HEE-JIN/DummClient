#include "CSchedule.h"
#include "ScheduleDefines.h"

CSchedule::CSchedule()
{
	m_vecSchedules.push_back(SCHEDULE_TYPE_AUTH);
	m_vecSchedules.push_back(SCHEDULE_TYPE_CONNECTINFO);
	m_vecSchedules.push_back(SCHEDULE_TYPE_TEMP001);
	m_vecSchedules.push_back(SCHEDULE_TYPE_TEMP002);
	m_vecSchedules.push_back(SCHEDULE_TYPE_LOGIN);
	m_vecSchedules.push_back(SCHEDULE_TYPE_LOGIN_CHANGE_ZONE);
	m_iLogicScheduleIndex = static_cast<int>(m_vecSchedules.size());
}
