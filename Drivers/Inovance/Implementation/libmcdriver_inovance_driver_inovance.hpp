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


Abstract: This is the class declaration of CDriver_Inovance

*/


#ifndef __LIBMCDRIVER_INOVANCE_DRIVER_INOVANCE
#define __LIBMCDRIVER_INOVANCE_DRIVER_INOVANCE

#include "libmcdriver_inovance_interfaces.hpp"
#include "libmcdriver_inovance_interfaceexception.hpp"

// Parent classes
#include "libmcdriver_inovance_driver.hpp"
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4250)
#endif

// Include custom headers here.
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>


namespace LibMCDriver_Inovance {
namespace Impl {


/*************************************************************************************************************************
 Class declaration of CInovanceRegisterBlock
**************************************************************************************************************************/

class CInovanceRegisterBlock {
public:
	std::string m_sName;
	uint32_t m_nAddress;
	uint32_t m_nCount;

	std::vector<uint16_t> m_Registers;
	bool m_bValid;

	CInovanceRegisterBlock(const std::string& sName, uint32_t nAddress, uint32_t nCount);
};


/*************************************************************************************************************************
 Class declaration of CInovanceVariable
**************************************************************************************************************************/

class CInovanceVariable {
public:
	std::string m_sName;
	std::string m_sDescription;
	LibMCDriver_Inovance::eVariableType m_VariableType;
	uint32_t m_nAddress;
	// Bit number 1..16, 1 being the least significant bit of the register. 0 for non-bit variables.
	uint32_t m_nBit;
	bool m_bWritable;

	size_t m_nBlockIndex;
	uint32_t m_nOffsetInBlock;

	CInovanceVariable();

	uint32_t getRegisterCount() const;
};


/*************************************************************************************************************************
 Class declaration of CDriver_Inovance 
**************************************************************************************************************************/

class CDriver_Inovance : public virtual IDriver_Inovance, public virtual CDriver {
protected:

	std::string m_sName;
	std::string m_sType;

	LibMCEnv::PDriverEnvironment m_pDriverEnvironment;

	bool m_bIsInSimulationMode;
	std::atomic<bool> m_bWritesEnabled;

	std::string m_sIPAddress;
	uint32_t m_nPort;
	uint32_t m_nUnitID;
	uint32_t m_nTimeOutInMs;

	uint32_t m_nMajorVersion;
	uint32_t m_nMinorVersion;
	uint32_t m_nPatchVersion;

	bool m_bLowWordFirst;
	uint32_t m_nPollingIntervalInMs;
	uint32_t m_nReconnectDelayInMs;

	std::vector<CInovanceRegisterBlock> m_RegisterBlocks;
	std::vector<CInovanceVariable> m_Variables;
	std::map<std::string, size_t> m_VariableMap;

	// Guards m_RegisterBlocks data, m_ErrorState, m_sLastError and m_nPollCount between the polling thread and API calls.
	std::mutex m_DataMutex;
	LibMCDriver_Inovance::eErrorState m_ErrorState;
	std::string m_sLastError;
	uint64_t m_nPollCount;

	// Serializes Modbus transactions of the polling thread and the write calls.
	std::mutex m_ConnectionMutex;
	LibMCEnv::PTCPIPConnection m_pConnection;
	uint16_t m_nTransactionID;

	std::thread m_PollingThread;
	std::atomic<bool> m_bPollingThreadRunning;
	std::atomic<bool> m_bCancelPolling;
	std::atomic<bool> m_bConnectionAlive;
	std::atomic<bool> m_bRefreshRequested;

	void pollingThreadLoop();
	void pollAllBlocks();
	void invalidateAllBlocks();
	void setErrorState(LibMCDriver_Inovance::eErrorState errorState, const std::string& sErrorMessage);
	void sleepInterruptible(uint32_t nDelayInMs);

	// The Modbus functions and pollAllBlocks must be called with m_ConnectionMutex locked.
	void executeRequest(const std::vector<uint8_t>& RequestPDU, std::vector<uint8_t>& ResponsePDU);
	void readHoldingRegisters(uint32_t nAddress, uint32_t nCount, std::vector<uint16_t>& Registers);
	void writeSingleRegister(uint32_t nAddress, uint16_t nValue);
	void receiveExactly(size_t nCount, std::vector<uint8_t>& Buffer);

	CInovanceVariable& findVariable(const std::string& sName);
	// Must be called with m_DataMutex locked.
	uint32_t readRawValue(const CInovanceVariable& variable);
	double decodeDoubleValue(const CInovanceVariable& variable, uint32_t nRawValue);
	int64_t decodeIntegerValue(const CInovanceVariable& variable, uint32_t nRawValue);

	CInovanceVariable& findWritableVariable(const std::string& sName);
	void splitRawValue(const CInovanceVariable& variable, uint32_t nRawValue, std::vector<uint16_t>& Registers);
	void updateCachedRegisters(const CInovanceVariable& variable, const std::vector<uint16_t>& Registers);
	void writeBit(const CInovanceVariable& variable, bool bValue, uint32_t nTimeOutInMs);
	void writeRawValue(const CInovanceVariable& variable, uint32_t nRawValue, uint32_t nTimeOutInMs);
	void waitForReadBack(const CInovanceVariable& variable, const std::vector<uint16_t>& ExpectedRegisters, uint16_t nCompareMask, uint32_t nTimeOutInMs);
	// Runs Modbus requests of an API call under m_ConnectionMutex. Drops the connection after a timeout
	// or an invalid answer, so that the polling thread reconnects with a clean stream.
	void runTransaction(const std::function<void()>& Transaction);

public:

	CDriver_Inovance(const std::string& sName, const std::string& sType, LibMCEnv::PDriverEnvironment pDriverEnvironment);

	virtual ~CDriver_Inovance();

	void Configure(const std::string& sConfigurationString) override;

	std::string GetName() override;

	std::string GetType() override;

	void GetVersion(LibMCDriver_Inovance_uint32& nMajor, LibMCDriver_Inovance_uint32& nMinor, LibMCDriver_Inovance_uint32& nMicro, std::string& sBuild) override;

	void QueryParameters() override;

	void QueryParametersEx(LibMCEnv::PDriverStatusUpdateSession pDriverUpdateInstance) override;

	void SetToSimulationMode() override;

	bool IsSimulationMode() override;

	void Connect(const std::string & sIPAddress, const LibMCDriver_Inovance_uint32 nPort, const LibMCDriver_Inovance_uint32 nUnitID, const LibMCDriver_Inovance_uint32 nTimeOutInMs) override;

	void Disconnect() override;

	bool IsConnected() override;

	LibMCDriver_Inovance::eErrorState GetErrorState() override;

	std::string GetIPAddress() override;

	LibMCDriver_Inovance_uint32 GetPort() override;

	LibMCDriver_Inovance_uint32 GetUnitID() override;

	LibMCDriver_Inovance_uint32 GetTimeOut() override;

	void SetWritesEnabled(const bool bWritesEnabled) override;

	bool WritesAreEnabled() override;

	void RefreshNow() override;

	bool VariableExists(const std::string & sName) override;

	LibMCDriver_Inovance::eVariableType GetVariableType(const std::string & sName) override;

	bool VariableIsWritable(const std::string & sName) override;

	bool GetBoolValue(const std::string & sName) override;

	LibMCDriver_Inovance_int64 GetIntegerValue(const std::string & sName) override;

	LibMCDriver_Inovance_double GetDoubleValue(const std::string & sName) override;

	void SetBoolValue(const std::string & sName, const bool bValue, const LibMCDriver_Inovance_uint32 nTimeOutInMs) override;

	void SetIntegerValue(const std::string & sName, const LibMCDriver_Inovance_int64 nValue, const LibMCDriver_Inovance_uint32 nTimeOutInMs) override;

	void SetDoubleValue(const std::string & sName, const LibMCDriver_Inovance_double dValue, const LibMCDriver_Inovance_uint32 nTimeOutInMs) override;

	void PulseBit(const std::string & sName, const LibMCDriver_Inovance_uint32 nDurationInMs) override;

};

} // namespace Impl
} // namespace LibMCDriver_Inovance

#ifdef _MSC_VER
#pragma warning(pop)
#endif
#endif // __LIBMCDRIVER_INOVANCE_DRIVER_INOVANCE
