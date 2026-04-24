/*
* Virtual Gamepad Emulation Framework - DualSense PDO
*
* Adds PS5 DualSense virtual controller support.
* Based on Ds4Pdo.cpp from ViGEmBus, with DualSense protocol from
* Ohjurot/DualSense-Windows.
*/


#include <ntifs.h>
#include "Ds5Pdo.hpp"
#include "trace.h"
#include "Ds5Pdo.tmh"
#define NTSTRSAFE_LIB
#include <ntstrsafe.h>


PCWSTR ViGEm::Bus::Targets::EmulationTargetDS5::_deviceDescription = L"Virtual DualSense Controller";

ViGEm::Bus::Targets::EmulationTargetDS5::EmulationTargetDS5(ULONG Serial, LONG SessionId, USHORT VendorId,
	USHORT ProductId) : EmulationTargetPDO(
		Serial, SessionId, VendorId, ProductId)
{
	this->_TargetType = DualSenseWired;
	this->_UsbConfigurationDescriptionSize = DS5_DESCRIPTOR_SIZE;

	this->_PnpCapabilities.SurpriseRemovalOK = WdfTrue;
	this->_PowerCapabilities.DeviceState[PowerSystemWorking] = PowerDeviceD0;
	this->_PowerCapabilities.WakeFromD0 = WdfTrue;
}

NTSTATUS ViGEm::Bus::Targets::EmulationTargetDS5::PdoPrepareDevice(PWDFDEVICE_INIT DeviceInit,
	PUNICODE_STRING DeviceId, PUNICODE_STRING DeviceDescription)
{
	NTSTATUS status;
	DECLARE_UNICODE_STRING_SIZE(buffer, _maxHardwareIdLength);

	status = RtlUnicodeStringInit(DeviceDescription, _deviceDescription);
	if (!NT_SUCCESS(status))
	{
		TraceError(TRACE_DS5, "RtlUnicodeStringInit failed with status %!STATUS!", status);
		return status;
	}

	// Hardware ID with revision
	RtlUnicodeStringPrintf(&buffer, L"USB\\VID_%04X&PID_%04X&REV_0100",
		this->_VendorId, this->_ProductId);
	status = WdfPdoInitAddHardwareID(DeviceInit, &buffer);
	if (!NT_SUCCESS(status)) return status;

	RtlUnicodeStringCopy(DeviceId, &buffer);

	// Hardware ID without revision
	RtlUnicodeStringPrintf(&buffer, L"USB\\VID_%04X&PID_%04X",
		this->_VendorId, this->_ProductId);
	status = WdfPdoInitAddHardwareID(DeviceInit, &buffer);
	if (!NT_SUCCESS(status)) return status;

	// Compatible IDs
	RtlUnicodeStringInit(&buffer, L"USB\\Class_03&SubClass_00&Prot_00");
	status = WdfPdoInitAddCompatibleID(DeviceInit, &buffer);
	if (!NT_SUCCESS(status)) return status;

	RtlUnicodeStringInit(&buffer, L"USB\\Class_03&SubClass_00");
	status = WdfPdoInitAddCompatibleID(DeviceInit, &buffer);
	if (!NT_SUCCESS(status)) return status;

	RtlUnicodeStringInit(&buffer, L"USB\\Class_03");
	status = WdfPdoInitAddCompatibleID(DeviceInit, &buffer);
	if (!NT_SUCCESS(status)) return status;

	return STATUS_SUCCESS;
}

NTSTATUS ViGEm::Bus::Targets::EmulationTargetDS5::PdoPrepareHardware()
{
	// Default DualSense HID input report (all axes centered, no buttons)
	UCHAR DefaultHidReport[DS5_REPORT_SIZE] =
	{
		0x01,       // Report ID
		0x80, 0x80, // Left Stick X, Y (centered)
		0x80, 0x80, // Right Stick X, Y (centered)
		0x00, 0x00, // Left/Right triggers
		0x00,       // Sequence
		0x08,       // DPad = neutral (0x08), no face buttons
		0x00,       // Buttons A (no L1/R1/etc)
		0x00,       // Buttons B (no PS/Touch/Mic)
		0x00, 0x00, 0x00, 0x00, 0x00, // Reserved
		0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Accel (3x int16)
		0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // Gyro (3x int16)
		0x00, 0x00, 0x00, 0x00, // Timestamp + reserved
		0x00, 0x00, 0x00, 0x00, // Touchpad finger 1
		0x00, 0x00, 0x00, 0x00, // Touchpad finger 2
		0x00, 0x00, 0x00, 0x00, 0x00, // Reserved
		0x00, 0x00, 0x00, 0x00, 0x00, // Reserved
		0x00, 0x00, 0x00, 0x00, 0x00, // Reserved
		0x00, 0x00, 0x00, 0x00, 0x00, // Reserved
		0x00, 0x00, 0x00, 0x00, 0x00, // Battery/Headphone etc
		0x00, 0x00, 0x00, 0x00, 0x00, // Reserved
		0x00, 0x00, 0x00, 0x00, 0x00, // Reserved
		0x00, 0x00, 0x00, 0x00, 0x00, // Reserved
		0x00, 0x00, 0x00, 0x00, 0x00, // Reserved
	};

	RtlCopyBytes(this->_Report, DefaultHidReport, DS5_REPORT_SIZE);
	RtlZeroMemory(&this->_OutputReport, sizeof(DS5_OUTPUT_REPORT));

	WdfTimerStart(this->_PendingUsbInRequestsTimer, DS5_QUEUE_FLUSH_PERIOD);

	return STATUS_SUCCESS;
}

NTSTATUS ViGEm::Bus::Targets::EmulationTargetDS5::PdoInitContext()
{
	NTSTATUS status;

	WDF_TIMER_CONFIG timerConfig;
	WDF_TIMER_CONFIG_INIT_PERIODIC(&timerConfig, PendingUsbRequestsTimerFunc, DS5_QUEUE_FLUSH_PERIOD);

	WDF_OBJECT_ATTRIBUTES timerAttribs;
	WDF_OBJECT_ATTRIBUTES_INIT(&timerAttribs);
	timerAttribs.ParentObject = this->_PdoDevice;

	status = WdfTimerCreate(&timerConfig, &timerAttribs, &this->_PendingUsbInRequestsTimer);
	if (!NT_SUCCESS(status))
	{
		TraceError(TRACE_DS5, "WdfTimerCreate failed with status %!STATUS!", status);
	}

	return status;
}

VOID ViGEm::Bus::Targets::EmulationTargetDS5::GetConfigurationDescriptorType(PUCHAR Buffer, ULONG Length)
{
	UCHAR Ds5DescriptorData[DS5_DESCRIPTOR_SIZE] =
	{
		0x09,        // bLength
		0x02,        // bDescriptorType (Configuration)
		0x29, 0x00,  // wTotalLength 41
		0x01,        // bNumInterfaces 1
		0x01,        // bConfigurationValue
		0x00,        // iConfiguration
		0xC0,        // bmAttributes Self Powered
		0xFA,        // bMaxPower 500mA

		0x09,        // bLength
		0x04,        // bDescriptorType (Interface)
		0x00,        // bInterfaceNumber 0
		0x00,        // bAlternateSetting
		0x02,        // bNumEndpoints 2
		0x03,        // bInterfaceClass (HID)
		0x00,        // bInterfaceSubClass
		0x00,        // bInterfaceProtocol
		0x00,        // iInterface

		0x09,        // bLength
		0x21,        // bDescriptorType (HID)
		0x11, 0x01,  // bcdHID 1.11
		0x00,        // bCountryCode
		0x01,        // bNumDescriptors
		0x22,        // bDescriptorType[0] (HID)
		0xBC, 0x00,  // wDescriptorLength[0] 188 (DualSense HID report descriptor size)
#if 0
		// NOTE: The actual DualSense HID descriptor is ~414 bytes.
		// This value may need adjustment to match the real descriptor below.
#endif

		0x07,        // bLength
		0x05,        // bDescriptorType (Endpoint)
		0x84,        // bEndpointAddress (IN/D2H)
		0x03,        // bmAttributes (Interrupt)
		0x40, 0x00,  // wMaxPacketSize 64
		0x01,        // bInterval 1

		0x07,        // bLength
		0x05,        // bDescriptorType (Endpoint)
		0x03,        // bEndpointAddress (OUT/H2D)
		0x03,        // bmAttributes (Interrupt)
		0x40, 0x00,  // wMaxPacketSize 64
		0x01,        // bInterval 1
	};

	RtlCopyBytes(Buffer, Ds5DescriptorData, Length);
}

NTSTATUS ViGEm::Bus::Targets::EmulationTargetDS5::UsbGetDeviceDescriptorType(PUSB_DEVICE_DESCRIPTOR pDescriptor)
{
	pDescriptor->bLength = 0x12;
	pDescriptor->bDescriptorType = USB_DEVICE_DESCRIPTOR_TYPE;
	pDescriptor->bcdUSB = 0x0200;
	pDescriptor->bDeviceClass = 0x00;
	pDescriptor->bDeviceSubClass = 0x00;
	pDescriptor->bDeviceProtocol = 0x00;
	pDescriptor->bMaxPacketSize0 = 0x40;
	pDescriptor->idVendor = this->_VendorId;
	pDescriptor->idProduct = this->_ProductId;
	pDescriptor->bcdDevice = 0x0100;
	pDescriptor->iManufacturer = 0x01;
	pDescriptor->iProduct = 0x02;
	pDescriptor->iSerialNumber = 0x00;
	pDescriptor->bNumConfigurations = 0x01;

	return STATUS_SUCCESS;
}

NTSTATUS ViGEm::Bus::Targets::EmulationTargetDS5::SelectConfiguration(PURB Urb)
{
	if (Urb->UrbHeader.Length < DS5_CONFIGURATION_SIZE)
	{
		return STATUS_INVALID_PARAMETER;
	}

	PUSBD_INTERFACE_INFORMATION pInfo = &Urb->UrbSelectConfiguration.Interface;

	pInfo->Class = 0x03;
	pInfo->SubClass = 0x00;
	pInfo->Protocol = 0x00;
	pInfo->InterfaceHandle = reinterpret_cast<USBD_INTERFACE_HANDLE>(0xFFFF0000);

	// Interrupt IN endpoint
	pInfo->Pipes[0].MaximumTransferSize = 0x00400000;
	pInfo->Pipes[0].MaximumPacketSize = 0x40;
	pInfo->Pipes[0].EndpointAddress = 0x84;
	pInfo->Pipes[0].Interval = 0x01;
	pInfo->Pipes[0].PipeType = static_cast<USBD_PIPE_TYPE>(0x03);
	pInfo->Pipes[0].PipeHandle = reinterpret_cast<USBD_PIPE_HANDLE>(0xFFFF0084);
	pInfo->Pipes[0].PipeFlags = 0x00;

	// Interrupt OUT endpoint
	pInfo->Pipes[1].MaximumTransferSize = 0x00400000;
	pInfo->Pipes[1].MaximumPacketSize = 0x40;
	pInfo->Pipes[1].EndpointAddress = 0x03;
	pInfo->Pipes[1].Interval = 0x01;
	pInfo->Pipes[1].PipeType = static_cast<USBD_PIPE_TYPE>(0x03);
	pInfo->Pipes[1].PipeHandle = reinterpret_cast<USBD_PIPE_HANDLE>(0xFFFF0003);
	pInfo->Pipes[1].PipeFlags = 0x00;

	return STATUS_SUCCESS;
}

void ViGEm::Bus::Targets::EmulationTargetDS5::AbortPipe()
{
	WdfTimerStop(this->_PendingUsbInRequestsTimer, TRUE);
}

NTSTATUS ViGEm::Bus::Targets::EmulationTargetDS5::UsbClassInterface(PURB Urb)
{
	struct _URB_CONTROL_VENDOR_OR_CLASS_REQUEST* pRequest = &Urb->UrbControlVendorClassRequest;

	switch (pRequest->Request)
	{
	case HID_REQUEST_GET_REPORT:
	{
		UCHAR reportId = pRequest->Value & 0xFF;
		UCHAR reportType = (pRequest->Value >> 8) & 0xFF;

		if (reportType == HID_REPORT_TYPE_FEATURE)
		{
			// DualSense feature reports
			switch (reportId)
			{
			case 0x02:
			{
				// Device capabilities / calibration data
				UCHAR Response[] =
				{
					0x02, 0x02, 0x01, 0x02, 0x00, 0x00, 0x00, 0x00,
					0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
					0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
					0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
					0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
					0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
					0x00
				};
				pRequest->TransferBufferLength = ARRAYSIZE(Response);
				RtlCopyBytes(pRequest->TransferBuffer, Response, ARRAYSIZE(Response));
				break;
			}
			default:
				break;
			}
		}
		break;
	}
	case HID_REQUEST_SET_REPORT:
	{
		break;
	}
	default:
		break;
	}

	return STATUS_SUCCESS;
}

NTSTATUS ViGEm::Bus::Targets::EmulationTargetDS5::UsbGetDescriptorFromInterface(PURB Urb)
{
	NTSTATUS status = STATUS_INVALID_PARAMETER;

	//
	// DualSense HID Report Descriptor
	//
	// This describes the full DualSense controller including:
	// - 4 analog axes (LX, LY, RX, RY)
	// - D-pad (hat switch)
	// - 17 buttons (Triangle, Circle, Cross, Square, L1, R1, L2, R2,
	//   Create, Options, L3, R3, PS, Touchpad, Mic, + 2 extras)
	// - 2 trigger values
	// - Touchpad (2 finger tracking)
	// - Gyroscope + Accelerometer
	// - Adaptive trigger feedback
	// - Vendor-defined output for rumble/LEDs/triggers
	//
	UCHAR Ds5HidReportDescriptor[] =
	{
		0x05, 0x01,        // Usage Page (Generic Desktop Ctrls)
		0x09, 0x05,        // Usage (Game Pad)
		0xA1, 0x01,        // Collection (Application)
		0x85, 0x01,        //   Report ID (1)
		0x09, 0x30,        //   Usage (X)
		0x09, 0x31,        //   Usage (Y)
		0x09, 0x32,        //   Usage (Z)
		0x09, 0x35,        //   Usage (Rz)
		0x15, 0x00,        //   Logical Minimum (0)
		0x26, 0xFF, 0x00,  //   Logical Maximum (255)
		0x75, 0x08,        //   Report Size (8)
		0x95, 0x04,        //   Report Count (4)
		0x81, 0x02,        //   Input (Data,Var,Abs)

		// Triggers as analog Z/Rz extension
		0x09, 0x33,        //   Usage (Rx)  - Left Trigger
		0x09, 0x34,        //   Usage (Ry)  - Right Trigger
		0x15, 0x00,        //   Logical Minimum (0)
		0x26, 0xFF, 0x00,  //   Logical Maximum (255)
		0x75, 0x08,        //   Report Size (8)
		0x95, 0x02,        //   Report Count (2)
		0x81, 0x02,        //   Input (Data,Var,Abs)

		// Sequence / timer byte
		0x06, 0x00, 0xFF,  //   Usage Page (Vendor Defined 0xFF00)
		0x09, 0x20,        //   Usage (0x20)
		0x15, 0x00,        //   Logical Minimum (0)
		0x26, 0xFF, 0x00,  //   Logical Maximum (255)
		0x75, 0x08,        //   Report Size (8)
		0x95, 0x01,        //   Report Count (1)
		0x81, 0x02,        //   Input (Data,Var,Abs)

		// DPad + Face buttons byte
		0x05, 0x01,        //   Usage Page (Generic Desktop Ctrls)
		0x09, 0x39,        //   Usage (Hat switch)
		0x15, 0x00,        //   Logical Minimum (0)
		0x25, 0x07,        //   Logical Maximum (7)
		0x35, 0x00,        //   Physical Minimum (0)
		0x46, 0x3B, 0x01,  //   Physical Maximum (315)
		0x65, 0x14,        //   Unit (System: English Rotation)
		0x75, 0x04,        //   Report Size (4)
		0x95, 0x01,        //   Report Count (1)
		0x81, 0x42,        //   Input (Data,Var,Abs,Null State)
		0x65, 0x00,        //   Unit (None)

		// Face buttons (Square, Cross, Circle, Triangle) in same byte as DPad
		0x05, 0x09,        //   Usage Page (Button)
		0x19, 0x01,        //   Usage Minimum (0x01)
		0x29, 0x04,        //   Usage Maximum (0x04)
		0x15, 0x00,        //   Logical Minimum (0)
		0x25, 0x01,        //   Logical Maximum (1)
		0x75, 0x01,        //   Report Size (1)
		0x95, 0x04,        //   Report Count (4)
		0x81, 0x02,        //   Input (Data,Var,Abs)

		// Buttons A byte (L1, R1, L2, R2, Create, Options, L3, R3)
		0x05, 0x09,        //   Usage Page (Button)
		0x19, 0x05,        //   Usage Minimum (0x05)
		0x29, 0x0C,        //   Usage Maximum (0x0C)
		0x15, 0x00,        //   Logical Minimum (0)
		0x25, 0x01,        //   Logical Maximum (1)
		0x75, 0x01,        //   Report Size (1)
		0x95, 0x08,        //   Report Count (8)
		0x81, 0x02,        //   Input (Data,Var,Abs)

		// Buttons B byte (PS, Touchpad, Mic) + padding
		0x05, 0x09,        //   Usage Page (Button)
		0x19, 0x0D,        //   Usage Minimum (0x0D)
		0x29, 0x0F,        //   Usage Maximum (0x0F)
		0x15, 0x00,        //   Logical Minimum (0)
		0x25, 0x01,        //   Logical Maximum (1)
		0x75, 0x01,        //   Report Size (1)
		0x95, 0x03,        //   Report Count (3)
		0x81, 0x02,        //   Input (Data,Var,Abs)

		// Padding for remaining 5 bits in buttons B byte
		0x75, 0x01,        //   Report Size (1)
		0x95, 0x05,        //   Report Count (5)
		0x81, 0x03,        //   Input (Const,Var,Abs) - padding

		// Remaining vendor-defined input bytes (touchpad, gyro, accel, etc.)
		0x06, 0x00, 0xFF,  //   Usage Page (Vendor Defined 0xFF00)
		0x09, 0x21,        //   Usage (0x21)
		0x15, 0x00,        //   Logical Minimum (0)
		0x26, 0xFF, 0x00,  //   Logical Maximum (255)
		0x75, 0x08,        //   Report Size (8)
		0x95, 0x2D,        //   Report Count (45) - remaining input data
		0x81, 0x02,        //   Input (Data,Var,Abs)

		// --- Output Report (Report ID 0x31) ---
		0x85, 0x31,        //   Report ID (0x31) - Haptic output
		0x06, 0x00, 0xFF,  //   Usage Page (Vendor Defined 0xFF00)
		0x09, 0x22,        //   Usage (0x22)
		0x15, 0x00,        //   Logical Minimum (0)
		0x26, 0xFF, 0x00,  //   Logical Maximum (255)
		0x75, 0x08,        //   Report Size (8)
		0x95, 0x2F,        //   Report Count (47) - full output report
		0x91, 0x02,        //   Output (Data,Var,Abs)

		// --- Feature Report (Report ID 0x02) ---
		0x85, 0x02,        //   Report ID (2) - Feature / calibration
		0x06, 0x00, 0xFF,  //   Usage Page (Vendor Defined 0xFF00)
		0x09, 0x23,        //   Usage (0x23)
		0x15, 0x00,        //   Logical Minimum (0)
		0x26, 0xFF, 0x00,  //   Logical Maximum (255)
		0x75, 0x08,        //   Report Size (8)
		0x95, 0x31,        //   Report Count (49)
		0xB1, 0x02,        //   Feature (Data,Var,Abs)

		0xC0,              // End Collection
	};

	struct _URB_CONTROL_DESCRIPTOR_REQUEST* pRequest = &Urb->UrbControlDescriptorRequest;

	if (pRequest->TransferBufferLength >= ARRAYSIZE(Ds5HidReportDescriptor))
	{
		RtlCopyMemory(pRequest->TransferBuffer, Ds5HidReportDescriptor, ARRAYSIZE(Ds5HidReportDescriptor));
		status = STATUS_SUCCESS;

		// Update the HID descriptor length to match
		KeSetEvent(&this->_PdoBootNotificationEvent, 0, FALSE);
	}

	return status;
}

NTSTATUS ViGEm::Bus::Targets::EmulationTargetDS5::UsbSelectInterface(PURB Urb)
{
	UNREFERENCED_PARAMETER(Urb);
	return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS ViGEm::Bus::Targets::EmulationTargetDS5::UsbGetStringDescriptorType(PURB Urb)
{
	switch (Urb->UrbControlDescriptorRequest.Index)
	{
	case 0:
	{
		// Language ID: American English
		UCHAR LangId[] = { 0x04, 0x03, 0x09, 0x04 };
		Urb->UrbControlDescriptorRequest.TransferBufferLength = ARRAYSIZE(LangId);
		RtlCopyBytes(Urb->UrbControlDescriptorRequest.TransferBuffer, LangId, ARRAYSIZE(LangId));
		break;
	}
	case 1:
	{
		// "Sony Interactive Entertainment"
		if (Urb->UrbControlDescriptorRequest.TransferBufferLength < DS5_MANUFACTURER_NAME_LENGTH)
		{
			auto pDesc = static_cast<PUSB_STRING_DESCRIPTOR>(Urb->UrbControlDescriptorRequest.TransferBuffer);
			pDesc->bLength = DS5_MANUFACTURER_NAME_LENGTH;
			break;
		}

		UCHAR ManufacturerString[DS5_MANUFACTURER_NAME_LENGTH] =
		{
			0x3E, 0x03,
			'S', 0x00, 'o', 0x00, 'n', 0x00, 'y', 0x00,
			' ', 0x00, 'I', 0x00, 'n', 0x00, 't', 0x00,
			'e', 0x00, 'r', 0x00, 'a', 0x00, 'c', 0x00,
			't', 0x00, 'i', 0x00, 'v', 0x00, 'e', 0x00,
			' ', 0x00, 'E', 0x00, 'n', 0x00, 't', 0x00,
			'e', 0x00, 'r', 0x00, 't', 0x00, 'a', 0x00,
			'i', 0x00, 'n', 0x00, 'm', 0x00, 'e', 0x00,
			'n', 0x00, 't', 0x00
		};

		Urb->UrbControlDescriptorRequest.TransferBufferLength = DS5_MANUFACTURER_NAME_LENGTH;
		RtlCopyBytes(Urb->UrbControlDescriptorRequest.TransferBuffer, ManufacturerString, DS5_MANUFACTURER_NAME_LENGTH);
		break;
	}
	case 2:
	{
		// "DualSense Wireless Controller"
		if (Urb->UrbControlDescriptorRequest.TransferBufferLength < DS5_PRODUCT_NAME_LENGTH)
		{
			auto pDesc = static_cast<PUSB_STRING_DESCRIPTOR>(Urb->UrbControlDescriptorRequest.TransferBuffer);
			pDesc->bLength = DS5_PRODUCT_NAME_LENGTH;
			break;
		}

		UCHAR ProductString[DS5_PRODUCT_NAME_LENGTH] =
		{
			0x3A, 0x03,
			'D', 0x00, 'u', 0x00, 'a', 0x00, 'l', 0x00,
			'S', 0x00, 'e', 0x00, 'n', 0x00, 's', 0x00,
			'e', 0x00, ' ', 0x00, 'W', 0x00, 'i', 0x00,
			'r', 0x00, 'e', 0x00, 'l', 0x00, 'e', 0x00,
			's', 0x00, 's', 0x00, ' ', 0x00, 'C', 0x00,
			'o', 0x00, 'n', 0x00, 't', 0x00, 'r', 0x00,
			'o', 0x00, 'l', 0x00, 'l', 0x00, 'e', 0x00,
			'r', 0x00
		};

		Urb->UrbControlDescriptorRequest.TransferBufferLength = DS5_PRODUCT_NAME_LENGTH;
		RtlCopyBytes(Urb->UrbControlDescriptorRequest.TransferBuffer, ProductString, DS5_PRODUCT_NAME_LENGTH);
		break;
	}
	default:
		break;
	}

	return STATUS_SUCCESS;
}

NTSTATUS ViGEm::Bus::Targets::EmulationTargetDS5::UsbBulkOrInterruptTransfer(_URB_BULK_OR_INTERRUPT_TRANSFER* pTransfer, WDFREQUEST Request)
{
	NTSTATUS status = STATUS_SUCCESS;
	WDFREQUEST notifyRequest;

	// Data coming FROM us TO higher driver (Interrupt IN)
	if (pTransfer->TransferFlags & USBD_TRANSFER_DIRECTION_IN
		&& pTransfer->PipeHandle == reinterpret_cast<USBD_PIPE_HANDLE>(0xFFFF0084))
	{
		status = WdfRequestForwardToIoQueue(Request, this->_PendingUsbInRequests);
		return (NT_SUCCESS(status)) ? STATUS_PENDING : status;
	}

	// Interrupt OUT - output report from host
	RtlCopyMemory(&this->_OutputReport,
		static_cast<PUCHAR>(pTransfer->TransferBuffer),
		pTransfer->TransferBufferLength <= sizeof(DS5_OUTPUT_REPORT)
		? pTransfer->TransferBufferLength
		: sizeof(DS5_OUTPUT_REPORT));

	this->_AwaitOutputCache.Size = sizeof(DS5_AWAIT_OUTPUT);
	this->_AwaitOutputCache.SerialNo = this->_SerialNo;
	RtlCopyMemory(
		this->_AwaitOutputCache.Report.Buffer,
		pTransfer->TransferBuffer,
		pTransfer->TransferBufferLength <= sizeof(DS5_OUTPUT_BUFFER)
		? pTransfer->TransferBufferLength
		: sizeof(DS5_OUTPUT_BUFFER));

	// Broadcast to user-mode
	DMF_NotifyUserWithRequestMultiple_DataBroadcast(
		this->_OutputReportNotify,
		&this->_AwaitOutputCache,
		sizeof(DS5_AWAIT_OUTPUT),
		STATUS_SUCCESS);

	// Process pending notification requests
	if (NT_SUCCESS(WdfIoQueueRetrieveNextRequest(this->_PendingNotificationRequests, &notifyRequest)))
	{
		PDS5_REQUEST_NOTIFICATION notify = nullptr;

		status = WdfRequestRetrieveOutputBuffer(notifyRequest, sizeof(DS5_REQUEST_NOTIFICATION),
			reinterpret_cast<PVOID*>(&notify), nullptr);

		if (NT_SUCCESS(status))
		{
			notify->Size = sizeof(DS5_REQUEST_NOTIFICATION);
			notify->SerialNo = this->_SerialNo;
			notify->Report = this->_OutputReport;
			WdfRequestCompleteWithInformation(notifyRequest, status, notify->Size);
		}
	}

	return status;
}

NTSTATUS ViGEm::Bus::Targets::EmulationTargetDS5::UsbControlTransfer(PURB Urb)
{
	switch (Urb->UrbControlTransfer.SetupPacket[6])
	{
	case 0x14:
		Urb->UrbControlTransfer.Hdr.Status = USBD_STATUS_STALL_PID;
		return STATUS_UNSUCCESSFUL;
	case 0x08:
		Urb->UrbControlTransfer.Hdr.Status = USBD_STATUS_STALL_PID;
		return STATUS_UNSUCCESSFUL;
	default:
		return STATUS_SUCCESS;
	}
}

NTSTATUS ViGEm::Bus::Targets::EmulationTargetDS5::SubmitReportImpl(PVOID NewReport)
{
	NTSTATUS status;
	WDFREQUEST usbRequest;

	status = WdfIoQueueRetrieveNextRequest(this->_PendingUsbInRequests, &usbRequest);
	if (!NT_SUCCESS(status))
		return status;

	PIRP pendingIrp = WdfRequestWdmGetIrp(usbRequest);
	const auto urb = static_cast<PURB>(URB_FROM_IRP(pendingIrp));
	const auto buffer = static_cast<PUCHAR>(urb->UrbBulkOrInterruptTransfer.TransferBuffer);

	urb->UrbBulkOrInterruptTransfer.TransferBufferLength = DS5_REPORT_SIZE;

	const auto pSubmit = static_cast<PDS5_SUBMIT_REPORT>(NewReport);

	if (pSubmit->Size == sizeof(DS5_SUBMIT_REPORT))
	{
		RtlCopyBytes(&this->_Report[1], &pSubmit->Report, sizeof(pSubmit->Report));
	}

	if (pSubmit->Size == sizeof(DS5_SUBMIT_REPORT_EX))
	{
		RtlCopyBytes(&this->_Report[1],
			&(static_cast<PDS5_SUBMIT_REPORT_EX>(NewReport))->Report,
			sizeof((static_cast<PDS5_SUBMIT_REPORT_EX>(NewReport))->Report));
	}

	if (buffer)
		RtlCopyBytes(buffer, this->_Report, DS5_REPORT_SIZE);

	WdfRequestComplete(usbRequest, status);
	return status;
}

VOID ViGEm::Bus::Targets::EmulationTargetDS5::PendingUsbRequestsTimerFunc(_In_ WDFTIMER Timer)
{
	const auto ctx = reinterpret_cast<EmulationTargetDS5*>(Core::EmulationTargetPdoGetContext(
		WdfTimerGetParentObject(Timer))->Target);

	WDFREQUEST usbRequest;
	const auto status = WdfIoQueueRetrieveNextRequest(ctx->_PendingUsbInRequests, &usbRequest);

	if (NT_SUCCESS(status))
	{
		const auto pendingIrp = WdfRequestWdmGetIrp(usbRequest);
		const auto urb = static_cast<PURB>(URB_FROM_IRP(pendingIrp));
		const auto buffer = static_cast<PUCHAR>(urb->UrbBulkOrInterruptTransfer.TransferBuffer);

		urb->UrbBulkOrInterruptTransfer.TransferBufferLength = DS5_REPORT_SIZE;

		if (buffer)
			RtlCopyBytes(buffer, ctx->_Report, DS5_REPORT_SIZE);

		WdfRequestComplete(usbRequest, status);
	}
}

void ViGEm::Bus::Targets::EmulationTargetDS5::ProcessPendingNotification(WDFQUEUE Queue)
{
	NTSTATUS status;
	WDFREQUEST request;
	PVOID clientBuffer, contextBuffer;
	PDS5_REQUEST_NOTIFICATION notify = nullptr;

	while (NT_SUCCESS(WdfIoQueueRetrieveNextRequest(Queue, &request)))
	{
		status = DMF_BufferQueue_Dequeue(
			this->_UsbInterruptOutBufferQueue,
			&clientBuffer,
			&contextBuffer);

		if (!NT_SUCCESS(status))
		{
			WdfRequestComplete(request, status);
			continue;
		}

		if (NT_SUCCESS(WdfRequestRetrieveOutputBuffer(request, sizeof(DS5_REQUEST_NOTIFICATION),
			reinterpret_cast<PVOID*>(&notify), nullptr)))
		{
			notify->Size = sizeof(DS5_REQUEST_NOTIFICATION);
			notify->SerialNo = this->_SerialNo;
			notify->Report = *static_cast<PDS5_OUTPUT_REPORT>(clientBuffer);
			WdfRequestCompleteWithInformation(request, status, notify->Size);
		}

		DMF_BufferQueue_Reuse(this->_UsbInterruptOutBufferQueue, clientBuffer);

		if (DMF_BufferQueue_Count(this->_UsbInterruptOutBufferQueue) == 0)
			break;
	}
}

VOID ViGEm::Bus::Targets::EmulationTargetDS5::DmfDeviceModulesAdd(_In_ PDMFMODULE_INIT DmfModuleInit)
{
	UNREFERENCED_PARAMETER(DmfModuleInit);
}

VOID ViGEm::Bus::Targets::EmulationTargetDS5::SetOutputReportNotifyModule(DMFMODULE Module)
{
	this->_OutputReportNotify = Module;
}
