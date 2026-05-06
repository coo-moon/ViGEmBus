/*
* Virtual Gamepad Emulation Framework - DualSense PDO
*
* Adds PS5 DualSense virtual controller support.
* Based on Ds4Pdo pattern from ViGEmBus.
*/


#pragma once

#include "EmulationTargetPDO.hpp"
#include <ViGEm/km/BusShared.h>


namespace ViGEm::Bus::Targets
{
	class EmulationTargetDS5 : public Core::EmulationTargetPDO
	{
	public:
		EmulationTargetDS5(ULONG Serial, LONG SessionId, USHORT VendorId = 0x054C, USHORT ProductId = 0x0CE6);

		NTSTATUS PdoPrepareDevice(PWDFDEVICE_INIT DeviceInit,
			PUNICODE_STRING DeviceId,
			PUNICODE_STRING DeviceDescription) override;

		NTSTATUS PdoPrepareHardware() override;

		NTSTATUS PdoInitContext() override;

		VOID GetConfigurationDescriptorType(PUCHAR Buffer, ULONG Length) override;

		NTSTATUS UsbGetDeviceDescriptorType(PUSB_DEVICE_DESCRIPTOR pDescriptor) override;

		NTSTATUS SelectConfiguration(PURB Urb) override;

		void AbortPipe() override;

		NTSTATUS UsbClassInterface(PURB Urb) override;

		NTSTATUS UsbGetDescriptorFromInterface(PURB Urb) override;

		NTSTATUS UsbSelectInterface(PURB Urb) override;

		NTSTATUS UsbGetStringDescriptorType(PURB Urb) override;

		NTSTATUS UsbBulkOrInterruptTransfer(_URB_BULK_OR_INTERRUPT_TRANSFER* pTransfer, WDFREQUEST Request) override;

		NTSTATUS UsbControlTransfer(PURB Urb) override;

		NTSTATUS SubmitReportImpl(PVOID NewReport) override;

		VOID SetOutputReportNotifyModule(DMFMODULE Module);

	private:
		static EVT_WDF_TIMER PendingUsbRequestsTimerFunc;

	protected:
		void ProcessPendingNotification(WDFQUEUE Queue) override;

		void DmfDeviceModulesAdd(_In_ PDMFMODULE_INIT DmfModuleInit) override;
	private:
		static PCWSTR _deviceDescription;

		static const int HID_REQUEST_GET_REPORT = 0x01;
		static const int HID_REQUEST_SET_REPORT = 0x09;
		static const int HID_REPORT_TYPE_FEATURE = 0x03;

		static const int DS5_DESCRIPTOR_SIZE = 0x0029;
#if defined(_X86_)
		static const int DS5_CONFIGURATION_SIZE = 0x0050;
#else
		static const int DS5_CONFIGURATION_SIZE = 0x0070;
#endif

		// DualSense: "Sony Interactive Entertainment" = 30 UTF-16 chars + header = 62 bytes
		static const int DS5_MANUFACTURER_NAME_LENGTH = 0x3E;
		// DualSense: "DualSense Wireless Controller" = 28 UTF-16 chars + header = 58 bytes
		static const int DS5_PRODUCT_NAME_LENGTH = 0x3C;

		static const int DS5_REPORT_SIZE = 0x40;
		static const int DS5_QUEUE_FLUSH_PERIOD = 0x04;

		//
		// HID Input Report buffer
		//
		UCHAR _Report[DS5_REPORT_SIZE];

		//
		// Output report cache
		//
		DS5_OUTPUT_REPORT _OutputReport;

		//
		// Timer for dispatching interrupt transfer
		//
		WDFTIMER _PendingUsbInRequestsTimer;

		//
		// User-mode notification on new output report
		//
		DMFMODULE _OutputReportNotify;

		//
		// Memory for full output report request
		//
		DS5_AWAIT_OUTPUT _AwaitOutputCache;
	};
}
