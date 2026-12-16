/*++

Copyright (C) 2026 Autodesk Inc.

All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:
    * Redistributions of source code must retain the above copyright
      notice, this list of conditions and the following disclaimer.
    * Redistributions in binary form must reproduce the above copyright
      notice, this list of conditions and the following disclaimer in the
      documentation and/or other materials provided with the distribution.
    * Neither the name of the Autodesk Inc. nor the
      names of its contributors may be used to endorse or promote products
      derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS 'AS IS' AND
ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL AUTODESK INC. BE LIABLE FOR ANY
DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
(INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.


Abstract: This is a stub class definition of CDriver_Inovance

*/

#include "libmcdriver_inovance_driver_inovance.hpp"
#include "libmcdriver_inovance_interfaceexception.hpp"

// Include custom headers here.
#include "pugixml.hpp"

#include <chrono>
#include <cmath>
#include <cstring>
#include <limits>

#define __STRINGIZE(x) #x
#define __STRINGIZE_VALUE_OF(x) __STRINGIZE(x)

#define INOVANCE_CONFIGURATIONSCHEMA "http://schemas.autodesk.com/amc/inovanceprotocol/2026/12"

#define INOVANCE_MAXREGISTERADDRESS 65535
// Modbus TCP allows at most 125 registers per read holding registers request.
#define INOVANCE_MAXREGISTERSPERREQUEST 125
#define INOVANCE_DEFAULTPOLLINGINTERVAL 250
#define INOVANCE_MINPOLLINGINTERVAL 20
#define INOVANCE_DEFAULTRECONNECTDELAY 2000
#define INOVANCE_MAXPULSEDURATION 10000
#define INOVANCE_READBACKINTERVAL 20

#define MODBUS_FUNCTION_READHOLDINGREGISTERS 0x03
#define MODBUS_FUNCTION_WRITESINGLEREGISTER 0x06
#define MODBUS_EXCEPTIONFLAG 0x80
#define MODBUS_MBAPHEADERSIZE 7

#define INOVANCE_PARAMETER_CONNECTED "plc_connected"
#define INOVANCE_PARAMETER_POLLCOUNT "plc_pollcount"
#define INOVANCE_PARAMETER_LASTERROR "plc_lasterror"

using namespace LibMCDriver_Inovance::Impl;


static LibMCDriver_Inovance::eVariableType ParseVariableType(const std::string& sType, const std::string& sVariableName)
{
	if (sType == "bit")
		return LibMCDriver_Inovance::eVariableType::Bit;
	if (sType == "uint16")
		return LibMCDriver_Inovance::eVariableType::UInt16;
	if (sType == "int16")
		return LibMCDriver_Inovance::eVariableType::Int16;
	if (sType == "uint32")
		return LibMCDriver_Inovance::eVariableType::UInt32;
	if (sType == "int32")
		return LibMCDriver_Inovance::eVariableType::Int32;
	if (sType == "float32")
		return LibMCDriver_Inovance::eVariableType::Float32;

	throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDVARIABLETYPE, "invalid variable type \"" + sType + "\" of variable " + sVariableName + " (must be bit, uint16, int16, uint32, int32 or float32)");
}


/*************************************************************************************************************************
 Class definition of CInovanceRegisterBlock
**************************************************************************************************************************/

CInovanceRegisterBlock::CInovanceRegisterBlock(const std::string& sName, uint32_t nAddress, uint32_t nCount)
	: m_sName(sName), m_nAddress(nAddress), m_nCount(nCount), m_bValid(false)
{
	m_Registers.resize(nCount, 0);
}


/*************************************************************************************************************************
 Class definition of CInovanceVariable
**************************************************************************************************************************/

CInovanceVariable::CInovanceVariable()
	: m_VariableType(LibMCDriver_Inovance::eVariableType::Unknown),
	m_nAddress(0),
	m_nBit(0),
	m_bWritable(false),
	m_nBlockIndex(0),
	m_nOffsetInBlock(0)
{
}

uint32_t CInovanceVariable::getRegisterCount() const
{
	switch (m_VariableType) {
	case LibMCDriver_Inovance::eVariableType::UInt32:
	case LibMCDriver_Inovance::eVariableType::Int32:
	case LibMCDriver_Inovance::eVariableType::Float32:
		return 2;
	default:
		return 1;
	}
}


/*************************************************************************************************************************
 Class definition of CDriver_Inovance 
**************************************************************************************************************************/

CDriver_Inovance::CDriver_Inovance(const std::string& sName, const std::string& sType, LibMCEnv::PDriverEnvironment pDriverEnvironment)
	: m_sName(sName),
	m_sType(sType),
	m_pDriverEnvironment(pDriverEnvironment),
	m_bIsInSimulationMode(false),
	m_bWritesEnabled(false),
	m_nPort(0),
	m_nUnitID(0),
	m_nTimeOutInMs(0),
	m_nMajorVersion(0),
	m_nMinorVersion(0),
	m_nPatchVersion(0),
	m_bLowWordFirst(true),
	m_nPollingIntervalInMs(INOVANCE_DEFAULTPOLLINGINTERVAL),
	m_nReconnectDelayInMs(INOVANCE_DEFAULTRECONNECTDELAY),
	m_ErrorState(LibMCDriver_Inovance::eErrorState::NoError),
	m_nPollCount(0),
	m_nTransactionID(0),
	m_bPollingThreadRunning(false),
	m_bCancelPolling(false),
	m_bConnectionAlive(false),
	m_bRefreshRequested(false)
{
	if (pDriverEnvironment.get() == nullptr)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDPARAM);
}

CDriver_Inovance::~CDriver_Inovance()
{
	try {
		Disconnect();
	}
	catch (...) {
	}

	m_pDriverEnvironment = nullptr;
}

void CDriver_Inovance::Configure(const std::string& sConfigurationString)
{
	if (sConfigurationString.empty())
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDDRIVERPROTOCOL);

	pugi::xml_document doc;
	pugi::xml_parse_result result = doc.load_string(sConfigurationString.c_str());
	if (!result)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_COULDNOTPARSEDRIVERPROTOCOL);

	pugi::xml_node configurationNode = doc.child("driverconfiguration");
	if (configurationNode.empty())
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDDRIVERPROTOCOL);

	pugi::xml_attribute xmlnsAttrib = configurationNode.attribute("xmlns");
	if (xmlnsAttrib.empty())
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_NOCONFIGURATIONSCHEMA);
	if (std::string(xmlnsAttrib.as_string()) != INOVANCE_CONFIGURATIONSCHEMA)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDCONFIGURATIONSCHEMA);

	pugi::xml_node versionNode = configurationNode.child("version");
	if (versionNode.empty())
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_NOVERSIONDEFINITION);

	m_nMajorVersion = versionNode.attribute("major").as_uint(0);
	m_nMinorVersion = versionNode.attribute("minor").as_uint(0);
	m_nPatchVersion = versionNode.attribute("patch").as_uint(0);

	pugi::xml_node protocolNode = configurationNode.child("protocol");
	if (!protocolNode.empty()) {
		std::string sWordOrder = protocolNode.attribute("wordorder").as_string("lowwordfirst");
		if (sWordOrder == "lowwordfirst")
			m_bLowWordFirst = true;
		else if (sWordOrder == "highwordfirst")
			m_bLowWordFirst = false;
		else
			throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDWORDORDER, "invalid word order: " + sWordOrder);

		m_nPollingIntervalInMs = protocolNode.attribute("pollinginterval").as_uint(INOVANCE_DEFAULTPOLLINGINTERVAL);
		if (m_nPollingIntervalInMs < INOVANCE_MINPOLLINGINTERVAL)
			m_nPollingIntervalInMs = INOVANCE_MINPOLLINGINTERVAL;
		m_nReconnectDelayInMs = protocolNode.attribute("reconnectdelay").as_uint(INOVANCE_DEFAULTRECONNECTDELAY);
	}

	m_RegisterBlocks.clear();
	m_Variables.clear();
	m_VariableMap.clear();

	for (pugi::xml_node blockNode : configurationNode.children("registerblock")) {
		std::string sBlockName = blockNode.attribute("name").as_string();
		int64_t nAddress = blockNode.attribute("address").as_llong(-1);
		int64_t nCount = blockNode.attribute("count").as_llong(0);

		if ((nAddress < 0) || (nAddress > INOVANCE_MAXREGISTERADDRESS))
			throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDREGISTERADDRESS, "invalid address of register block " + sBlockName);
		if ((nCount < 1) || (nCount > INOVANCE_MAXREGISTERSPERREQUEST) || (nAddress + nCount - 1 > INOVANCE_MAXREGISTERADDRESS))
			throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDREGISTERCOUNT, "invalid register count of register block " + sBlockName + " (must be 1 to " + std::to_string(INOVANCE_MAXREGISTERSPERREQUEST) + ")");

		m_RegisterBlocks.push_back(CInovanceRegisterBlock(sBlockName, (uint32_t)nAddress, (uint32_t)nCount));
	}

	for (pugi::xml_node variableNode : configurationNode.children("variable")) {
		CInovanceVariable variable;
		variable.m_sName = variableNode.attribute("name").as_string();
		if (variable.m_sName.empty())
			throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_MISSINGVARIABLENAME);
		if (m_VariableMap.find(variable.m_sName) != m_VariableMap.end())
			throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_DUPLICATEVARIABLENAME, "duplicate variable name: " + variable.m_sName);

		variable.m_sDescription = variableNode.attribute("description").as_string();
		variable.m_VariableType = ParseVariableType(variableNode.attribute("type").as_string(), variable.m_sName);
		variable.m_bWritable = variableNode.attribute("writable").as_bool(false);

		int64_t nAddress = variableNode.attribute("address").as_llong(-1);
		if ((nAddress < 0) || (nAddress > INOVANCE_MAXREGISTERADDRESS))
			throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDREGISTERADDRESS, "invalid address of variable " + variable.m_sName);
		variable.m_nAddress = (uint32_t)nAddress;

		if (variable.m_VariableType == LibMCDriver_Inovance::eVariableType::Bit) {
			int64_t nBit = variableNode.attribute("bit").as_llong(0);
			if ((nBit < 1) || (nBit > 16))
				throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDBITINDEX, "invalid bit of variable " + variable.m_sName + " (must be 1 to 16)");
			variable.m_nBit = (uint32_t)nBit;
		}

		uint32_t nRegisterCount = variable.getRegisterCount();
		bool bFoundBlock = false;
		for (size_t nBlockIndex = 0; nBlockIndex < m_RegisterBlocks.size(); nBlockIndex++) {
			auto& block = m_RegisterBlocks[nBlockIndex];
			if ((variable.m_nAddress >= block.m_nAddress) && (variable.m_nAddress + nRegisterCount <= block.m_nAddress + block.m_nCount)) {
				variable.m_nBlockIndex = nBlockIndex;
				variable.m_nOffsetInBlock = variable.m_nAddress - block.m_nAddress;
				bFoundBlock = true;
				break;
			}
		}
		if (!bFoundBlock)
			throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_VARIABLEOUTSIDEREGISTERBLOCK, "variable " + variable.m_sName + " is not inside a register block");

		m_VariableMap.insert(std::make_pair(variable.m_sName, m_Variables.size()));
		m_Variables.push_back(variable);
	}

	m_pDriverEnvironment->RegisterBoolParameter(INOVANCE_PARAMETER_CONNECTED, "PLC connection is alive", false);
	m_pDriverEnvironment->RegisterIntegerParameter(INOVANCE_PARAMETER_POLLCOUNT, "Number of successful PLC polling cycles", 0);
	m_pDriverEnvironment->RegisterStringParameter(INOVANCE_PARAMETER_LASTERROR, "Last PLC communication error", "");

	for (auto& variable : m_Variables) {
		std::string sDescription = variable.m_sDescription.empty() ? variable.m_sName : variable.m_sDescription;
		switch (variable.m_VariableType) {
		case LibMCDriver_Inovance::eVariableType::Bit:
			m_pDriverEnvironment->RegisterBoolParameter(variable.m_sName, sDescription, false);
			break;
		case LibMCDriver_Inovance::eVariableType::Float32:
			m_pDriverEnvironment->RegisterDoubleParameter(variable.m_sName, sDescription, 0.0);
			break;
		default:
			m_pDriverEnvironment->RegisterIntegerParameter(variable.m_sName, sDescription, 0);
			break;
		}
	}
}

std::string CDriver_Inovance::GetName()
{
	return m_sName;
}

std::string CDriver_Inovance::GetType()
{
	return m_sType;
}

void CDriver_Inovance::GetVersion(LibMCDriver_Inovance_uint32& nMajor, LibMCDriver_Inovance_uint32& nMinor, LibMCDriver_Inovance_uint32& nMicro, std::string& sBuild)
{
	nMajor = LIBMCDRIVER_INOVANCE_VERSION_MAJOR;
	nMinor = LIBMCDRIVER_INOVANCE_VERSION_MINOR;
	nMicro = LIBMCDRIVER_INOVANCE_VERSION_MICRO;
	sBuild = __STRINGIZE_VALUE_OF(__GITHASH);
}

void CDriver_Inovance::QueryParameters()
{
	QueryParametersEx(m_pDriverEnvironment->CreateStatusUpdateSession());
}

void CDriver_Inovance::QueryParametersEx(LibMCEnv::PDriverStatusUpdateSession pDriverUpdateInstance)
{
	if (pDriverUpdateInstance.get() == nullptr)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDPARAM);

	std::lock_guard<std::mutex> lockGuard(m_DataMutex);

	pDriverUpdateInstance->SetBoolParameter(INOVANCE_PARAMETER_CONNECTED, IsConnected());
	pDriverUpdateInstance->SetIntegerParameter(INOVANCE_PARAMETER_POLLCOUNT, (int64_t)m_nPollCount);
	pDriverUpdateInstance->SetStringParameter(INOVANCE_PARAMETER_LASTERROR, m_sLastError);

	for (auto& variable : m_Variables) {
		if (!m_RegisterBlocks[variable.m_nBlockIndex].m_bValid)
			continue;

		uint32_t nRawValue = readRawValue(variable);
		switch (variable.m_VariableType) {
		case LibMCDriver_Inovance::eVariableType::Bit:
			pDriverUpdateInstance->SetBoolParameter(variable.m_sName, nRawValue != 0);
			break;
		case LibMCDriver_Inovance::eVariableType::Float32:
			pDriverUpdateInstance->SetDoubleParameter(variable.m_sName, decodeDoubleValue(variable, nRawValue));
			break;
		default:
			pDriverUpdateInstance->SetIntegerParameter(variable.m_sName, decodeIntegerValue(variable, nRawValue));
			break;
		}
	}
}

void CDriver_Inovance::SetToSimulationMode()
{
	if (IsConnected())
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_SETSIMULATIONMODEBEFORECONNECTING);

	m_bIsInSimulationMode = true;
}

bool CDriver_Inovance::IsSimulationMode()
{
	return m_bIsInSimulationMode;
}

void CDriver_Inovance::Connect(const std::string & sIPAddress, const LibMCDriver_Inovance_uint32 nPort, const LibMCDriver_Inovance_uint32 nUnitID, const LibMCDriver_Inovance_uint32 nTimeOutInMs)
{
	if (nUnitID > 255)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDUNITID);

	Disconnect();

	m_sIPAddress = sIPAddress;
	m_nPort = nPort;
	m_nUnitID = nUnitID;
	m_nTimeOutInMs = nTimeOutInMs;

	if (m_bIsInSimulationMode) {
		std::lock_guard<std::mutex> lockGuard(m_DataMutex);
		for (auto& block : m_RegisterBlocks) {
			std::fill(block.m_Registers.begin(), block.m_Registers.end(), (uint16_t)0);
			block.m_bValid = true;
		}
		m_ErrorState = LibMCDriver_Inovance::eErrorState::NoError;
		m_sLastError = "";
		m_bConnectionAlive = true;
		return;
	}

	try {
		std::lock_guard<std::mutex> connectionLock(m_ConnectionMutex);
		m_nTransactionID = 0;
		m_pConnection = m_pDriverEnvironment->CreateTCPIPConnection(m_sIPAddress, m_nPort, m_nTimeOutInMs);
		if (!m_pConnection->IsConnected())
			throw std::runtime_error("could not connect to PLC at " + m_sIPAddress + ":" + std::to_string(m_nPort));

		// The first poll runs synchronously so that a wrong unit ID or register map fails Connect.
		pollAllBlocks();
	}
	catch (std::exception& E) {
		{
			std::lock_guard<std::mutex> connectionLock(m_ConnectionMutex);
			if (m_pConnection.get() != nullptr) {
				m_pConnection->Disconnect();
				m_pConnection = nullptr;
			}
		}
		invalidateAllBlocks();
		setErrorState(LibMCDriver_Inovance::eErrorState::ConnectionFailed, E.what());
		throw;
	}

	m_bConnectionAlive = true;
	m_bCancelPolling = false;
	m_bPollingThreadRunning = true;
	m_PollingThread = std::thread(&CDriver_Inovance::pollingThreadLoop, this);
}

void CDriver_Inovance::Disconnect()
{
	m_bCancelPolling = true;
	if (m_PollingThread.joinable())
		m_PollingThread.join();
	m_bPollingThreadRunning = false;

	{
		std::lock_guard<std::mutex> connectionLock(m_ConnectionMutex);
		if (m_pConnection.get() != nullptr) {
			m_pConnection->Disconnect();
			m_pConnection = nullptr;
		}
	}

	m_bConnectionAlive = false;
	invalidateAllBlocks();
}

bool CDriver_Inovance::IsConnected()
{
	return m_bConnectionAlive;
}

LibMCDriver_Inovance::eErrorState CDriver_Inovance::GetErrorState()
{
	std::lock_guard<std::mutex> lockGuard(m_DataMutex);
	return m_ErrorState;
}

std::string CDriver_Inovance::GetIPAddress()
{
	return m_sIPAddress;
}

LibMCDriver_Inovance_uint32 CDriver_Inovance::GetPort()
{
	return m_nPort;
}

LibMCDriver_Inovance_uint32 CDriver_Inovance::GetUnitID()
{
	return m_nUnitID;
}

LibMCDriver_Inovance_uint32 CDriver_Inovance::GetTimeOut()
{
	return m_nTimeOutInMs;
}

void CDriver_Inovance::SetWritesEnabled(const bool bWritesEnabled)
{
	m_bWritesEnabled = bWritesEnabled;
}

bool CDriver_Inovance::WritesAreEnabled()
{
	return m_bWritesEnabled;
}

void CDriver_Inovance::RefreshNow()
{
	if (m_bIsInSimulationMode)
		return;

	if (!m_bPollingThreadRunning)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_NOTCONNECTED);

	uint64_t nPollCountBefore;
	{
		std::lock_guard<std::mutex> lockGuard(m_DataMutex);
		nPollCountBefore = m_nPollCount;
	}

	m_bRefreshRequested = true;

	// Two completed cycles guarantee that one cycle started after the request.
	auto startTime = std::chrono::steady_clock::now();
	auto timeOut = std::chrono::milliseconds(2 * (m_nPollingIntervalInMs + m_nTimeOutInMs * (uint32_t)(m_RegisterBlocks.size() + 1)));
	while (true) {
		{
			std::lock_guard<std::mutex> lockGuard(m_DataMutex);
			if (m_nPollCount >= nPollCountBefore + 2)
				return;
		}

		if (std::chrono::steady_clock::now() - startTime > timeOut)
			throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_MODBUSTIMEOUT, "PLC refresh timed out");

		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
}

bool CDriver_Inovance::VariableExists(const std::string & sName)
{
	return m_VariableMap.find(sName) != m_VariableMap.end();
}

LibMCDriver_Inovance::eVariableType CDriver_Inovance::GetVariableType(const std::string & sName)
{
	return findVariable(sName).m_VariableType;
}

bool CDriver_Inovance::VariableIsWritable(const std::string & sName)
{
	return findVariable(sName).m_bWritable;
}

bool CDriver_Inovance::GetBoolValue(const std::string & sName)
{
	auto& variable = findVariable(sName);
	if (variable.m_VariableType != LibMCDriver_Inovance::eVariableType::Bit)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDVARIABLETYPE, "variable is not a bit: " + sName);

	std::lock_guard<std::mutex> lockGuard(m_DataMutex);
	return readRawValue(variable) != 0;
}

LibMCDriver_Inovance_int64 CDriver_Inovance::GetIntegerValue(const std::string & sName)
{
	auto& variable = findVariable(sName);
	if (variable.m_VariableType == LibMCDriver_Inovance::eVariableType::Float32)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDVARIABLETYPE, "variable is a float: " + sName);

	std::lock_guard<std::mutex> lockGuard(m_DataMutex);
	return decodeIntegerValue(variable, readRawValue(variable));
}

LibMCDriver_Inovance_double CDriver_Inovance::GetDoubleValue(const std::string & sName)
{
	auto& variable = findVariable(sName);
	if (variable.m_VariableType == LibMCDriver_Inovance::eVariableType::Bit)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDVARIABLETYPE, "variable is a bit: " + sName);

	std::lock_guard<std::mutex> lockGuard(m_DataMutex);
	return decodeDoubleValue(variable, readRawValue(variable));
}

void CDriver_Inovance::SetBoolValue(const std::string & sName, const bool bValue, const LibMCDriver_Inovance_uint32 nTimeOutInMs)
{
	auto& variable = findWritableVariable(sName);
	if (variable.m_VariableType != LibMCDriver_Inovance::eVariableType::Bit)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDVARIABLETYPE, "variable is not a bit: " + sName);

	writeBit(variable, bValue, nTimeOutInMs);
}

void CDriver_Inovance::SetIntegerValue(const std::string & sName, const LibMCDriver_Inovance_int64 nValue, const LibMCDriver_Inovance_uint32 nTimeOutInMs)
{
	auto& variable = findWritableVariable(sName);

	int64_t nMinValue = 0;
	int64_t nMaxValue = 0;
	switch (variable.m_VariableType) {
	case LibMCDriver_Inovance::eVariableType::Bit:
		if ((nValue != 0) && (nValue != 1))
			throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_VALUEOUTOFRANGE, "bit variable " + sName + " only accepts 0 or 1");
		writeBit(variable, nValue != 0, nTimeOutInMs);
		return;
	case LibMCDriver_Inovance::eVariableType::UInt16:
		nMaxValue = 65535;
		break;
	case LibMCDriver_Inovance::eVariableType::Int16:
		nMinValue = -32768;
		nMaxValue = 32767;
		break;
	case LibMCDriver_Inovance::eVariableType::UInt32:
		nMaxValue = (int64_t)UINT32_MAX;
		break;
	case LibMCDriver_Inovance::eVariableType::Int32:
		nMinValue = (int64_t)INT32_MIN;
		nMaxValue = (int64_t)INT32_MAX;
		break;
	default:
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDVARIABLETYPE, "variable is not an integer: " + sName);
	}

	if ((nValue < nMinValue) || (nValue > nMaxValue))
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_VALUEOUTOFRANGE, "value " + std::to_string(nValue) + " is out of range for variable " + sName);

	// Two's complement truncation gives the register content of the signed types.
	writeRawValue(variable, (uint32_t)nValue, nTimeOutInMs);
}

void CDriver_Inovance::SetDoubleValue(const std::string & sName, const LibMCDriver_Inovance_double dValue, const LibMCDriver_Inovance_uint32 nTimeOutInMs)
{
	auto& variable = findWritableVariable(sName);
	if (variable.m_VariableType != LibMCDriver_Inovance::eVariableType::Float32)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDVARIABLETYPE, "variable is not a float: " + sName);

	if (!std::isfinite(dValue) || (std::fabs(dValue) > (double)(std::numeric_limits<float>::max)()))
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_VALUEOUTOFRANGE, "value is out of range for variable " + sName);

	float fValue = (float)dValue;
	uint32_t nRawValue;
	static_assert (sizeof(fValue) == sizeof(nRawValue), "float must be 32 bit");
	memcpy(&nRawValue, &fValue, sizeof(nRawValue));

	writeRawValue(variable, nRawValue, nTimeOutInMs);
}

void CDriver_Inovance::PulseBit(const std::string & sName, const LibMCDriver_Inovance_uint32 nDurationInMs)
{
	auto& variable = findWritableVariable(sName);
	if (variable.m_VariableType != LibMCDriver_Inovance::eVariableType::Bit)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDVARIABLETYPE, "variable is not a bit: " + sName);
	if ((nDurationInMs < 1) || (nDurationInMs > INOVANCE_MAXPULSEDURATION))
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDPARAM, "pulse duration must be between 1 and " + std::to_string(INOVANCE_MAXPULSEDURATION) + " ms");

	writeBit(variable, true, 0);
	std::this_thread::sleep_for(std::chrono::milliseconds(nDurationInMs));
	// The register is read again, so that bits changed during the pulse are kept.
	writeBit(variable, false, 0);
}


CInovanceVariable& CDriver_Inovance::findWritableVariable(const std::string& sName)
{
	auto& variable = findVariable(sName);
	if (!m_bWritesEnabled)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_WRITESAREDISABLED);
	if (!variable.m_bWritable)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_VARIABLEISREADONLY, "variable is read only: " + sName);
	if (!m_bConnectionAlive)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_NOTCONNECTED, "cannot write " + sName + ": PLC is not connected");

	return variable;
}

void CDriver_Inovance::splitRawValue(const CInovanceVariable& variable, uint32_t nRawValue, std::vector<uint16_t>& Registers)
{
	if (variable.getRegisterCount() == 1) {
		Registers = { (uint16_t)(nRawValue & 0xffff) };
		return;
	}

	uint16_t nLowWord = (uint16_t)(nRawValue & 0xffff);
	uint16_t nHighWord = (uint16_t)(nRawValue >> 16);
	if (m_bLowWordFirst)
		Registers = { nLowWord, nHighWord };
	else
		Registers = { nHighWord, nLowWord };
}

void CDriver_Inovance::updateCachedRegisters(const CInovanceVariable& variable, const std::vector<uint16_t>& Registers)
{
	std::lock_guard<std::mutex> lockGuard(m_DataMutex);
	auto& block = m_RegisterBlocks[variable.m_nBlockIndex];
	for (size_t nIndex = 0; nIndex < Registers.size(); nIndex++)
		block.m_Registers[variable.m_nOffsetInBlock + nIndex] = Registers[nIndex];
}

void CDriver_Inovance::writeBit(const CInovanceVariable& variable, bool bValue, uint32_t nTimeOutInMs)
{
	uint16_t nMask = (uint16_t)(1 << (variable.m_nBit - 1));

	if (m_bIsInSimulationMode) {
		std::lock_guard<std::mutex> lockGuard(m_DataMutex);
		uint16_t& nRegister = m_RegisterBlocks[variable.m_nBlockIndex].m_Registers[variable.m_nOffsetInBlock];
		nRegister = bValue ? (nRegister | nMask) : (nRegister & ~nMask);
		return;
	}

	// The register is read from the PLC instead of the cache, because the PLC changes other bits of command registers by itself.
	std::vector<uint16_t> NewRegisters(1);
	runTransaction([&]() {
		std::vector<uint16_t> CurrentRegisters;
		readHoldingRegisters(variable.m_nAddress, 1, CurrentRegisters);
		NewRegisters[0] = bValue ? (CurrentRegisters[0] | nMask) : (CurrentRegisters[0] & ~nMask);
		if (NewRegisters[0] != CurrentRegisters[0])
			writeSingleRegister(variable.m_nAddress, NewRegisters[0]);
	});

	updateCachedRegisters(variable, NewRegisters);

	if (nTimeOutInMs > 0)
		waitForReadBack(variable, NewRegisters, nMask, nTimeOutInMs);
}

void CDriver_Inovance::writeRawValue(const CInovanceVariable& variable, uint32_t nRawValue, uint32_t nTimeOutInMs)
{
	std::vector<uint16_t> Registers;
	splitRawValue(variable, nRawValue, Registers);

	if (m_bIsInSimulationMode) {
		updateCachedRegisters(variable, Registers);
		return;
	}

	// Single register writes, as Vulcan does. The PLC sees both words within a few milliseconds.
	runTransaction([&]() {
		for (size_t nIndex = 0; nIndex < Registers.size(); nIndex++)
			writeSingleRegister(variable.m_nAddress + (uint32_t)nIndex, Registers[nIndex]);
	});

	updateCachedRegisters(variable, Registers);

	if (nTimeOutInMs > 0)
		waitForReadBack(variable, Registers, 0xffff, nTimeOutInMs);
}

void CDriver_Inovance::waitForReadBack(const CInovanceVariable& variable, const std::vector<uint16_t>& ExpectedRegisters, uint16_t nCompareMask, uint32_t nTimeOutInMs)
{
	auto startTime = std::chrono::steady_clock::now();
	while (true) {
		std::vector<uint16_t> CurrentRegisters;
		runTransaction([&]() {
			readHoldingRegisters(variable.m_nAddress, (uint32_t)ExpectedRegisters.size(), CurrentRegisters);
		});

		bool bMatches = true;
		for (size_t nIndex = 0; nIndex < ExpectedRegisters.size(); nIndex++) {
			if (((CurrentRegisters[nIndex] ^ ExpectedRegisters[nIndex]) & nCompareMask) != 0)
				bMatches = false;
		}
		if (bMatches)
			return;

		if (std::chrono::steady_clock::now() - startTime > std::chrono::milliseconds(nTimeOutInMs))
			throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_WRITEREADBACKTIMEOUT, "PLC did not confirm the new value of " + variable.m_sName + " within " + std::to_string(nTimeOutInMs) + " ms");

		std::this_thread::sleep_for(std::chrono::milliseconds(INOVANCE_READBACKINTERVAL));
	}
}

void CDriver_Inovance::runTransaction(const std::function<void()>& Transaction)
{
	std::lock_guard<std::mutex> connectionLock(m_ConnectionMutex);
	if ((m_pConnection.get() == nullptr) || (!m_pConnection->IsConnected()))
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_NOTCONNECTED, "PLC is not connected");

	try {
		Transaction();
	}
	catch (ELibMCDriver_InovanceInterfaceException& E) {
		// After an exception response or a wrong acknowledge the stream is still in sync.
		if ((E.getErrorCode() != LIBMCDRIVER_INOVANCE_ERROR_MODBUSEXCEPTIONRESPONSE) && (E.getErrorCode() != LIBMCDRIVER_INOVANCE_ERROR_WRITEACKNOWLEDGEMISMATCH))
			m_pConnection->Disconnect();
		throw;
	}
	catch (...) {
		m_pConnection->Disconnect();
		throw;
	}
}


void CDriver_Inovance::pollingThreadLoop()
{
	while (!m_bCancelPolling) {
		bool bSuccess = false;

		{
			std::lock_guard<std::mutex> connectionLock(m_ConnectionMutex);
			try {
				if ((m_pConnection.get() == nullptr) || (!m_pConnection->IsConnected())) {
					if (m_pConnection.get() == nullptr)
						m_pConnection = m_pDriverEnvironment->CreateTCPIPConnection(m_sIPAddress, m_nPort, m_nTimeOutInMs);
					else
						m_pConnection->Reconnect();
					m_nTransactionID = 0;
				}

				pollAllBlocks();
				bSuccess = true;
			}
			catch (ELibMCDriver_InovanceInterfaceException& E) {
				if (E.getErrorCode() == LIBMCDRIVER_INOVANCE_ERROR_MODBUSEXCEPTIONRESPONSE) {
					// The PLC answered, so the connection stays open.
					setErrorState(LibMCDriver_Inovance::eErrorState::ModbusError, E.what());
				}
				else {
					setErrorState(LibMCDriver_Inovance::eErrorState::ConnectionLost, E.what());
					if (m_pConnection.get() != nullptr)
						m_pConnection->Disconnect();
				}
			}
			catch (std::exception& E) {
				setErrorState(LibMCDriver_Inovance::eErrorState::ConnectionLost, E.what());
				try {
					if (m_pConnection.get() != nullptr)
						m_pConnection->Disconnect();
				}
				catch (...) {
				}
			}
		}

		m_bConnectionAlive = bSuccess;
		if (!bSuccess)
			invalidateAllBlocks();

		sleepInterruptible(bSuccess ? m_nPollingIntervalInMs : m_nReconnectDelayInMs);
	}
}

void CDriver_Inovance::pollAllBlocks()
{
	std::vector<std::vector<uint16_t>> blockData(m_RegisterBlocks.size());
	for (size_t nBlockIndex = 0; nBlockIndex < m_RegisterBlocks.size(); nBlockIndex++) {
		auto& block = m_RegisterBlocks[nBlockIndex];
		readHoldingRegisters(block.m_nAddress, block.m_nCount, blockData[nBlockIndex]);
	}

	std::lock_guard<std::mutex> lockGuard(m_DataMutex);
	for (size_t nBlockIndex = 0; nBlockIndex < m_RegisterBlocks.size(); nBlockIndex++) {
		m_RegisterBlocks[nBlockIndex].m_Registers = blockData[nBlockIndex];
		m_RegisterBlocks[nBlockIndex].m_bValid = true;
	}
	m_ErrorState = LibMCDriver_Inovance::eErrorState::NoError;
	m_nPollCount++;
}

void CDriver_Inovance::invalidateAllBlocks()
{
	std::lock_guard<std::mutex> lockGuard(m_DataMutex);
	for (auto& block : m_RegisterBlocks)
		block.m_bValid = false;
}

void CDriver_Inovance::setErrorState(LibMCDriver_Inovance::eErrorState errorState, const std::string& sErrorMessage)
{
	std::lock_guard<std::mutex> lockGuard(m_DataMutex);
	m_ErrorState = errorState;
	m_sLastError = sErrorMessage;
}

void CDriver_Inovance::sleepInterruptible(uint32_t nDelayInMs)
{
	auto endTime = std::chrono::steady_clock::now() + std::chrono::milliseconds(nDelayInMs);
	while (!m_bCancelPolling && (std::chrono::steady_clock::now() < endTime)) {
		if (m_bRefreshRequested) {
			m_bRefreshRequested = false;
			return;
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	}
}

void CDriver_Inovance::executeRequest(const std::vector<uint8_t>& RequestPDU, std::vector<uint8_t>& ResponsePDU)
{
	if (m_pConnection.get() == nullptr)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_NOTCONNECTED);
	if (RequestPDU.size() < 3)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDPARAM);

	m_nTransactionID++;
	uint16_t nTransactionID = m_nTransactionID;
	size_t nRequestLength = RequestPDU.size() + 1;

	std::vector<uint8_t> Request = {
		(uint8_t)(nTransactionID >> 8), (uint8_t)(nTransactionID & 0xff),
		0, 0,
		(uint8_t)(nRequestLength >> 8), (uint8_t)(nRequestLength & 0xff),
		(uint8_t)m_nUnitID
	};
	Request.insert(Request.end(), RequestPDU.begin(), RequestPDU.end());
	m_pConnection->SendBuffer(Request);

	std::vector<uint8_t> Header;
	receiveExactly(MODBUS_MBAPHEADERSIZE, Header);

	uint16_t nResponseTransactionID = (uint16_t)((Header[0] << 8) | Header[1]);
	uint16_t nProtocolID = (uint16_t)((Header[2] << 8) | Header[3]);
	uint16_t nLength = (uint16_t)((Header[4] << 8) | Header[5]);
	if ((nResponseTransactionID != nTransactionID) || (nProtocolID != 0) || (nLength < 3) || (nLength > 254))
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDMODBUSRESPONSE, "invalid Modbus header");
	if (Header[6] != (uint8_t)m_nUnitID)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDMODBUSRESPONSE, "Modbus response from unexpected unit " + std::to_string(Header[6]));

	receiveExactly((size_t)nLength - 1, ResponsePDU);

	uint8_t nFunctionCode = RequestPDU[0];
	uint32_t nAddress = ((uint32_t)RequestPDU[1] << 8) | RequestPDU[2];
	if (ResponsePDU[0] == (nFunctionCode | MODBUS_EXCEPTIONFLAG))
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_MODBUSEXCEPTIONRESPONSE, "Modbus exception " + std::to_string(ResponsePDU[1]) + " for function " + std::to_string(nFunctionCode) + " at address " + std::to_string(nAddress));
	if (ResponsePDU[0] != nFunctionCode)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDMODBUSRESPONSE, "Modbus response has function " + std::to_string(ResponsePDU[0]) + " instead of " + std::to_string(nFunctionCode));
}

void CDriver_Inovance::readHoldingRegisters(uint32_t nAddress, uint32_t nCount, std::vector<uint16_t>& Registers)
{
	if ((nCount < 1) || (nCount > INOVANCE_MAXREGISTERSPERREQUEST))
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDREGISTERCOUNT);

	std::vector<uint8_t> RequestPDU = {
		MODBUS_FUNCTION_READHOLDINGREGISTERS,
		(uint8_t)(nAddress >> 8), (uint8_t)(nAddress & 0xff),
		(uint8_t)(nCount >> 8), (uint8_t)(nCount & 0xff)
	};

	std::vector<uint8_t> PDU;
	executeRequest(RequestPDU, PDU);

	if ((PDU.size() < 2) || (PDU[1] != nCount * 2) || (PDU.size() != 2 + (size_t)nCount * 2))
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDMODBUSRESPONSE, "invalid read holding registers response");

	Registers.resize(nCount);
	for (uint32_t nIndex = 0; nIndex < nCount; nIndex++)
		Registers[nIndex] = (uint16_t)((PDU[2 + nIndex * 2] << 8) | PDU[3 + nIndex * 2]);
}

void CDriver_Inovance::writeSingleRegister(uint32_t nAddress, uint16_t nValue)
{
	if (nAddress > INOVANCE_MAXREGISTERADDRESS)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_INVALIDREGISTERADDRESS);

	std::vector<uint8_t> RequestPDU = {
		MODBUS_FUNCTION_WRITESINGLEREGISTER,
		(uint8_t)(nAddress >> 8), (uint8_t)(nAddress & 0xff),
		(uint8_t)(nValue >> 8), (uint8_t)(nValue & 0xff)
	};

	std::vector<uint8_t> PDU;
	executeRequest(RequestPDU, PDU);

	// The PLC echoes the request.
	if (PDU != RequestPDU)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_WRITEACKNOWLEDGEMISMATCH, "write acknowledge for address " + std::to_string(nAddress) + " does not match the request");
}

void CDriver_Inovance::receiveExactly(size_t nCount, std::vector<uint8_t>& Buffer)
{
	Buffer.clear();
	Buffer.reserve(nCount);

	// ReceiveData blocks in recv without a timeout, so every read waits for data first.
	while (Buffer.size() < nCount) {
		if (!m_pConnection->WaitForData(m_nTimeOutInMs))
			throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_MODBUSTIMEOUT, "PLC did not answer within " + std::to_string(m_nTimeOutInMs) + " ms");

		auto pPacket = m_pConnection->ReceiveData((LibMCEnv_uint32)(nCount - Buffer.size()), m_nTimeOutInMs);
		if (pPacket->IsEmpty())
			throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_MODBUSTIMEOUT, "PLC closed the connection");

		std::vector<uint8_t> Data;
		pPacket->GetData(Data);
		Buffer.insert(Buffer.end(), Data.begin(), Data.end());
	}
}

CInovanceVariable& CDriver_Inovance::findVariable(const std::string& sName)
{
	auto iIter = m_VariableMap.find(sName);
	if (iIter == m_VariableMap.end())
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_VARIABLENOTFOUND, "variable not found: " + sName);

	return m_Variables[iIter->second];
}

uint32_t CDriver_Inovance::readRawValue(const CInovanceVariable& variable)
{
	auto& block = m_RegisterBlocks[variable.m_nBlockIndex];
	if (!block.m_bValid)
		throw ELibMCDriver_InovanceInterfaceException(LIBMCDRIVER_INOVANCE_ERROR_NOVALIDDATA, "no valid PLC data for variable " + variable.m_sName);

	uint16_t nFirstWord = block.m_Registers[variable.m_nOffsetInBlock];

	switch (variable.m_VariableType) {
	case LibMCDriver_Inovance::eVariableType::Bit:
		return (nFirstWord >> (variable.m_nBit - 1)) & 1;

	case LibMCDriver_Inovance::eVariableType::UInt32:
	case LibMCDriver_Inovance::eVariableType::Int32:
	case LibMCDriver_Inovance::eVariableType::Float32: {
		uint16_t nSecondWord = block.m_Registers[variable.m_nOffsetInBlock + 1];
		if (m_bLowWordFirst)
			return ((uint32_t)nSecondWord << 16) | nFirstWord;
		return ((uint32_t)nFirstWord << 16) | nSecondWord;
	}

	default:
		return nFirstWord;
	}
}

double CDriver_Inovance::decodeDoubleValue(const CInovanceVariable& variable, uint32_t nRawValue)
{
	if (variable.m_VariableType == LibMCDriver_Inovance::eVariableType::Float32) {
		float fValue;
		static_assert (sizeof(fValue) == sizeof(nRawValue), "float must be 32 bit");
		memcpy(&fValue, &nRawValue, sizeof(fValue));
		return (double)fValue;
	}

	return (double)decodeIntegerValue(variable, nRawValue);
}

int64_t CDriver_Inovance::decodeIntegerValue(const CInovanceVariable& variable, uint32_t nRawValue)
{
	switch (variable.m_VariableType) {
	case LibMCDriver_Inovance::eVariableType::Int16:
		return (int64_t)(int16_t)(uint16_t)nRawValue;
	case LibMCDriver_Inovance::eVariableType::Int32:
		return (int64_t)(int32_t)nRawValue;
	default:
		return (int64_t)nRawValue;
	}
}
