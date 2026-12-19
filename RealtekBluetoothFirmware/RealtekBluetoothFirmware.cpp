//
//  RealtekBluetoothFirmware.cpp
//  RealtekBluetoothFirmware
//
//  Created by Nguyen12345tt on 2026/12/06.
//  Copyright © 2026 Nguyen12345tt. All rights reserved.
//
//  Based on the IntelBluetoothFirmware skeleton
//  originally created by zxystd <zxystd@foxmail.com> and maintained by lshbluesky.
//  SPDX-License-Identifier: GPL-3.0-only
//

#include "RealtekBluetoothFirmware.hpp"
#include "USBDeviceController.hpp"
#include "Log.h"

#include <libkern/libkern.h>
#include <libkern/OSKextLib.h>
#include <libkern/version.h>
#include <libkern/OSTypes.h>
#include <IOKit/usb/StandardUSB.h>

#define super IOService
OSDefineMetaClassAndStructors(RealtekBluetoothFirmware, IOService)

enum { kMyOffPowerState = 0, kMyOnPowerState = 1 };

#define kIOPMPowerOff 0

// Keep kIOPMLowPower as input requirement so IOUSBHostFamily can still enter USB idle suspend.
static IOPMPowerState kPowerStates[2] = {
    { 1, kIOPMPowerOff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 1, kIOPMPowerOn, kIOPMPowerOn, kIOPMLowPower, 0, 0, 0, 0, 0, 0, 0, 0 }
};

bool RealtekBluetoothFirmware::init(OSDictionary *dictionary)
{
    RTLog("Driver init()\n");
    return super::init(dictionary);
}

void RealtekBluetoothFirmware::free()
{
    RTLog("Driver free()\n");
    super::free();
}

IOService *RealtekBluetoothFirmware::probe(IOService *provider, SInt32 *score)
{
    if (!super::probe(provider, score)) {
        return NULL;
    }

    IOUSBHostDevice *device = OSDynamicCast(IOUSBHostDevice, provider);
    if (!device) {
        return NULL;
    }

    const StandardUSB::DeviceDescriptor *devDesc = device->getDeviceDescriptor();
    if (!devDesc) {
        return NULL;
    }

    // Ensure this USB device genuinely exposes a Bluetooth HCI interface (0xE0/0x01/0x01 + Interrupt IN),
    // preventing false matches on Realtek UVC webcams or Wi-Fi-only adapters when using class personalities.
    if (!USBDeviceController::hasBluetoothHCIInterface(device)) {
        return NULL;
    }

    OSBoolean *alreadyLoaded = OSDynamicCast(OSBoolean, device->getProperty("RealtekFirmwareLoaded"));
    if (alreadyLoaded && alreadyLoaded->isTrue()) {
        return NULL;
    }

    UInt16 vendorID  = USBToHost16(devDesc->idVendor);
    UInt16 productID = USBToHost16(devDesc->idProduct);
    RTLog("Matched Realtek Bluetooth USB device: name=%s VID=0x%04x PID=0x%04x\n",
          device->getName(), vendorID, productID);

    return this;
}

bool RealtekBluetoothFirmware::start(IOService *provider)
{
    RTLog("Driver start()\n");

    m_pDevice = OSDynamicCast(IOUSBHostDevice, provider);
    if (!m_pDevice) {
        RTLog("Provider is not IOUSBHostDevice\n");
        return false;
    }

    if (!super::start(provider)) {
        m_pDevice = NULL;
        return false;
    }

    PMinit();
    registerPowerDriver(this, kPowerStates, 2);
    provider->joinPMtree(this);
    makeUsable();

    uint32_t disableFlag = 0;
    if (PE_parse_boot_argn("-rtbtfwoff", &disableFlag, sizeof(disableFlag))) {
        RTLog("Disabled via -rtbtfwoff boot-arg\n");
        cleanUp();
        PMstop();
        super::stop(provider);
        return false;
    }

    if (!m_pDevice->open(this)) {
        RTLog("Failed to open IOUSBHostDevice\n");
        cleanUp();
        PMstop();
        super::stop(provider);
        return false;
    }

    m_pBtRealtek = new BtRealtek();
    if (!m_pBtRealtek || !m_pBtRealtek->initWithDevice(this, m_pDevice)) {
        RTLog("Failed to initialize BtRealtek USB transport\n");
        cleanUp();
        PMstop();
        super::stop(provider);
        return false;
    }

    if (!m_pBtRealtek->setup()) {
        RTLog("Realtek Bluetooth firmware setup failed\n");
        publishReg(false, "", "unknown", 0);
        cleanUp();
        PMstop();
        super::stop(provider);
        return false;
    }

    publishReg(true,
               m_pBtRealtek->getFirmwareName(),
               m_pBtRealtek->getHwInfo(),
               m_pBtRealtek->getRomVersion());
    cleanUp();
    RTLog("Firmware handoff complete; device released for macOS Bluetooth stack\n");
    return true;
}

void RealtekBluetoothFirmware::publishReg(bool isSucceed,
                                          const char *fwName,
                                          const char *hwInfo,
                                          uint8_t romVersion)
{
    if (!m_pDevice) {
        return;
    }
    m_pDevice->setProperty("FirmwareLoaded", isSucceed);
    m_pDevice->setProperty("RealtekFirmwareLoaded", isSucceed);
    if (isSucceed) {
        if (fwName) {
            setProperty("fw_name", fwName);
            m_pDevice->setProperty("fw_name", fwName);
        }
        if (hwInfo) {
            setProperty("hw_info", hwInfo);
            m_pDevice->setProperty("hw_info", hwInfo);
        }
        setProperty("rom_version", (unsigned long long)romVersion, 8);
        m_pBtRealtek->publishUploadInfo(this);
    }
    // Set IORegistry entry name on macOS 12+ (matching IntelBluetoothFirmware), while keeping
    // the hardware "USB Product Name" property intact so BlueToolFixup's Found_USB_Dongle patch
    // selects THIRD_PARTY_DONGLE instead of Broadcom BCM_4350C2 VSC initialization.
    if (version_major >= 21 && isSucceed) {
        m_pDevice->setName("Bluetooth USB Host Controller");
    }
}

void RealtekBluetoothFirmware::cleanUp()
{
    OSSafeReleaseNULL(m_pBtRealtek);
    if (m_pDevice) {
        if (m_pDevice->isOpen(this)) {
            m_pDevice->close(this);
        }
        m_pDevice = NULL;
    }
}

IOReturn RealtekBluetoothFirmware::setPowerState(unsigned long powerStateOrdinal, IOService *whatDevice)
{
    (void)powerStateOrdinal;
    (void)whatDevice;
    return IOPMAckImplied;
}

void RealtekBluetoothFirmware::stop(IOService *provider)
{
    RTLog("Driver stop()\n");
    cleanUp();
    PMstop();
    super::stop(provider);
}
