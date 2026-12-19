//
//  BtRealtek.cpp
//  RealtekBluetoothFirmware
//
//  Created by Nguyen12345tt on 2026/12/06.
//  Copyright © 2026 Nguyen12345tt. All rights reserved.
//
//  Based on the IntelBluetoothFirmware skeleton by zxystd <zxystd@foxmail.com> & lshbluesky,
//  and Realtek Bluetooth USB firmware loader logic from Linux drivers/bluetooth/btrtl.c.
//  SPDX-License-Identifier: GPL-3.0-only
//

#include "BtRealtek.hpp"
#include "FwData.h"
#include "Log.h"
#include "UploadPolicy.hpp"

#define super OSObject
OSDefineMetaClassAndStructors(BtRealtek, OSObject)

#define IC_INFO(lmps, hcir, hciv, bus) \
    .match_flags = IC_MATCH_FL_LMPSUBV | IC_MATCH_FL_HCIREV | IC_MATCH_FL_HCIVER | IC_MATCH_FL_HCIBUS, \
    .lmp_subver = (lmps), \
    .hci_rev = (hcir), \
    .hci_ver = (hciv), \
    .hci_bus = (bus)

static const RtlVendorCmd kRtlChipSubver = {{ 0x10, 0x38, 0x04, 0x28, 0x80 }};
static const RtlVendorCmd kRtlChipRev    = {{ 0x10, 0x3A, 0x04, 0x28, 0x80 }};
static const RtlVendorCmd kRtlSecProj    = {{ 0x10, 0xA4, 0xAD, 0x00, 0xB0 }};

static const RtlIdTableEntry kIcIdTable[] = {
    /* 8723A */
    { IC_INFO(RTL_ROM_LMP_8723A, 0xb, 0x6, HCI_USB),
      .chip_type = 0,
      .config_needed = false,
      .has_rom_version = false,
      .has_msft_ext = false,
      .fw_name  = "rtl8723a_fw",
      .cfg_name = NULL,
      .hw_info  = "rtl8723au" },

    /* 8723B */
    { IC_INFO(RTL_ROM_LMP_8723B, 0xb, 0x6, HCI_USB),
      .chip_type = 0,
      .config_needed = false,
      .has_rom_version = true,
      .has_msft_ext = false,
      .fw_name  = "rtl8723b_fw",
      .cfg_name = "rtl8723b_config",
      .hw_info  = "rtl8723bu" },

    /* 8723D */
    { IC_INFO(RTL_ROM_LMP_8723B, 0xd, 0x8, HCI_USB),
      .chip_type = 0,
      .config_needed = true,
      .has_rom_version = true,
      .has_msft_ext = false,
      .fw_name  = "rtl8723d_fw",
      .cfg_name = "rtl8723d_config",
      .hw_info  = "rtl8723du" },

    /* 8821A */
    { IC_INFO(RTL_ROM_LMP_8821A, 0xa, 0x6, HCI_USB),
      .chip_type = 0,
      .config_needed = false,
      .has_rom_version = true,
      .has_msft_ext = false,
      .fw_name  = "rtl8821a_fw",
      .cfg_name = "rtl8821a_config",
      .hw_info  = "rtl8821au" },

    /* 8821C */
    { IC_INFO(RTL_ROM_LMP_8821A, 0xc, 0x8, HCI_USB),
      .chip_type = 0,
      .config_needed = false,
      .has_rom_version = true,
      .has_msft_ext = true,
      .fw_name  = "rtl8821c_fw",
      .cfg_name = "rtl8821c_config",
      .hw_info  = "rtl8821cu" },

    /* 8761A */
    { IC_INFO(RTL_ROM_LMP_8761A, 0xa, 0x6, HCI_USB),
      .chip_type = 0,
      .config_needed = false,
      .has_rom_version = true,
      .has_msft_ext = false,
      .fw_name  = "rtl8761a_fw",
      .cfg_name = "rtl8761a_config",
      .hw_info  = "rtl8761au" },

    /* 8761BU */
    { IC_INFO(RTL_ROM_LMP_8761A, 0xb, 0xa, HCI_USB),
      .chip_type = 0,
      .config_needed = false,
      .has_rom_version = true,
      .has_msft_ext = true,
      .fw_name  = "rtl8761bu_fw",
      .cfg_name = "rtl8761bu_config",
      .hw_info  = "rtl8761bu" },

    /* 8761CU */
    { IC_INFO(RTL_ROM_LMP_8761A, 0x0e, 0, HCI_USB),
      .chip_type = 0,
      .config_needed = false,
      .has_rom_version = true,
      .has_msft_ext = true,
      .fw_name  = "rtl8761cu_fw",
      .cfg_name = "rtl8761cu_config",
      .hw_info  = "rtl8761cu" },

    /* 8822C USB */
    { IC_INFO(RTL_ROM_LMP_8822B, 0xc, 0xa, HCI_USB),
      .chip_type = 0,
      .config_needed = false,
      .has_rom_version = true,
      .has_msft_ext = true,
      .fw_name  = "rtl8822cu_fw",
      .cfg_name = "rtl8822cu_config",
      .hw_info  = "rtl8822cu" },

    /* 8822B */
    { IC_INFO(RTL_ROM_LMP_8822B, 0xb, 0x7, HCI_USB),
      .chip_type = 0,
      .config_needed = true,
      .has_rom_version = true,
      .has_msft_ext = true,
      .fw_name  = "rtl8822b_fw",
      .cfg_name = "rtl8822b_config",
      .hw_info  = "rtl8822bu" },

    /* 8852A */
    { IC_INFO(RTL_ROM_LMP_8852A, 0xa, 0xb, HCI_USB),
      .chip_type = 0,
      .config_needed = false,
      .has_rom_version = true,
      .has_msft_ext = true,
      .fw_name  = "rtl8852au_fw",
      .cfg_name = "rtl8852au_config",
      .hw_info  = "rtl8852au" },

    /* 8852B */
    { IC_INFO(RTL_ROM_LMP_8852A, 0xb, 0xb, HCI_USB),
      .chip_type = 0,
      .config_needed = false,
      .has_rom_version = true,
      .has_msft_ext = true,
      .fw_name  = "rtl8852bu_fw",
      .cfg_name = "rtl8852bu_config",
      .hw_info  = "rtl8852bu" },

    /* 8852C */
    { IC_INFO(RTL_ROM_LMP_8852A, 0xc, 0xc, HCI_USB),
      .chip_type = 0,
      .config_needed = false,
      .has_rom_version = true,
      .has_msft_ext = true,
      .fw_name  = "rtl8852cu_fw",
      .cfg_name = "rtl8852cu_config",
      .hw_info  = "rtl8852cu" },

    /* 8851B */
    { IC_INFO(RTL_ROM_LMP_8851B, 0xb, 0xc, HCI_USB),
      .chip_type = 0,
      .config_needed = false,
      .has_rom_version = true,
      .has_msft_ext = false,
      .fw_name  = "rtl8851bu_fw",
      .cfg_name = "rtl8851bu_config",
      .hw_info  = "rtl8851bu" },

    /* 8922A */
    { IC_INFO(RTL_ROM_LMP_8922A, 0xa, 0xc, HCI_USB),
      .chip_type = 0,
      .config_needed = false,
      .has_rom_version = true,
      .has_msft_ext = true,
      .fw_name  = "rtl8922au_fw",
      .cfg_name = "rtl8922au_config",
      .hw_info  = "rtl8922au" },

    /* 8852BT / 8852BE-VT */
    { IC_INFO(RTL_ROM_LMP_8852A, 0x87, 0xc, HCI_USB),
      .chip_type = 0,
      .config_needed = false,
      .has_rom_version = true,
      .has_msft_ext = true,
      .fw_name  = "rtl8852btu_fw",
      .cfg_name = "rtl8852btu_config",
      .hw_info  = "rtl8852btu" },
};

static const void *rtlIovPullData(RtlIovec *iov, u32 len)
{
    const void *data = iov->data;
    if (iov->len < len) {
        return NULL;
    }
    iov->data += len;
    iov->len  -= len;
    return data;
}

static bool insertOrderedSubsec(RtlSubsection **arrPtr,
                                u32 *countPtr,
                                u32 *capPtr,
                                const RtlSubsection &node)
{
    if (*countPtr >= *capPtr) {
        u32 oldCap = *capPtr;
        u32 newCap = (oldCap == 0) ? 16 : (oldCap * 2);
        RtlSubsection *newArr = (RtlSubsection *)IOMalloc(newCap * sizeof(RtlSubsection));
        if (!newArr) {
            return false;
        }
        if (*arrPtr && *countPtr > 0) {
            memcpy(newArr, *arrPtr, (*countPtr) * sizeof(RtlSubsection));
        }
        if (*arrPtr && oldCap > 0) {
            IOFree(*arrPtr, oldCap * sizeof(RtlSubsection));
        }
        *arrPtr = newArr;
        *capPtr = newCap;
    }

    RtlSubsection *arr = *arrPtr;
    u32 count = *countPtr;
    u32 insertIdx = count;
    for (u32 i = 0; i < count; i++) {
        if (arr[i].prio >= node.prio) {
            insertIdx = i;
            break;
        }
    }
    for (u32 j = count; j > insertIdx; j--) {
        arr[j] = arr[j - 1];
    }
    arr[insertIdx] = node;
    *countPtr = count + 1;
    return true;
}

static int parseSectionV2(u8 romVersion,
                          u8 keyId,
                          u32 opcode,
                          const u8 *data,
                          u32 len,
                          RtlSubsection **subsecsPtr,
                          u32 *subsecCountPtr,
                          u32 *subsecCapPtr)
{
    RtlIovec iov = { .data = data, .len = len };
    const RtlSectionHdr *hdr = (const RtlSectionHdr *)rtlIovPullData(&iov, sizeof(*hdr));
    if (!hdr) {
        return -1;
    }
    u16 numSubsecs = le16_to_cpu(hdr->num);
    int totalMatchedBytes = 0;

    for (u16 i = 0; i < numSubsecs; i++) {
        const RtlCommonSubsec *commonSubsec = (const RtlCommonSubsec *)rtlIovPullData(&iov, sizeof(*commonSubsec));
        if (!commonSubsec) {
            break;
        }
        u32 subsecLen = le32_to_cpu(commonSubsec->len);
        const u8 *ptr = (const u8 *)rtlIovPullData(&iov, subsecLen);
        if (!ptr) {
            break;
        }
        if (commonSubsec->eco != (u8)(romVersion + 1)) {
            continue;
        }
        if (opcode == RTL_PATCH_SECURITY_HEADER) {
            const RtlSecHdr *secHdr = (const RtlSecHdr *)commonSubsec;
            if (secHdr->key_id != keyId) {
                continue;
            }
        }

        RtlSubsection node;
        node.opcode = opcode;
        node.prio   = commonSubsec->prio;
        node.len    = subsecLen;
        node.data   = ptr;

        if (!insertOrderedSubsec(subsecsPtr, subsecCountPtr, subsecCapPtr, node)) {
            return -1;
        }
        totalMatchedBytes += (int)subsecLen;
    }
    return totalMatchedBytes;
}

static int parseFirmwareV2(uint8_t romVersion,
                           uint8_t keyId,
                           const uint8_t *fwData,
                           uint32_t fwLen,
                           uint8_t **outBuf,
                           uint32_t *outBufAllocSize)
{
    if (fwLen <= 7 + sizeof(RtlEpatchHeaderV2)) {
        return -1;
    }
    RtlIovec iov = {
        .data = fwData,
        .len  = fwLen - 7 /* Cut extension tail */
    };

    const RtlEpatchHeaderV2 *hdr = (const RtlEpatchHeaderV2 *)rtlIovPullData(&iov, sizeof(*hdr));
    if (!hdr) {
        return -1;
    }
    u32 numSections = le32_to_cpu(hdr->num_sections);
    RTLog("EPatch v2 FW version %08x-%08x, sections=%u\n",
          get_unaligned_le32(hdr->fw_version),
          get_unaligned_le32(hdr->fw_version + 4),
          numSections);

    RtlSubsection *subsecs = NULL;
    u32 subsecCount = 0;
    u32 subsecCap = 0;
    int totalLen = 0;

    for (u32 i = 0; i < numSections; i++) {
        const RtlSection *section = (const RtlSection *)rtlIovPullData(&iov, sizeof(*section));
        if (!section) {
            break;
        }
        u32 sectionLen = le32_to_cpu(section->len);
        u32 opcode     = le32_to_cpu(section->opcode);

        const u8 *ptr = (const u8 *)rtlIovPullData(&iov, sectionLen);
        if (!ptr) {
            break;
        }

        int rc = 0;
        switch (opcode) {
            case RTL_PATCH_SNIPPETS:
            case RTL_PATCH_DUMMY_HEADER:
                rc = parseSectionV2(romVersion, keyId, opcode, ptr, sectionLen,
                                    &subsecs, &subsecCount, &subsecCap);
                break;
            case RTL_PATCH_SECURITY_HEADER:
                if (!keyId) {
                    continue;
                }
                rc = parseSectionV2(romVersion, keyId, opcode, ptr, sectionLen,
                                    &subsecs, &subsecCount, &subsecCap);
                break;
            default:
                continue;
        }
        if (rc < 0) {
            RTLog("Parse v2 section (opcode=%u) failed\n", opcode);
            if (subsecs && subsecCap > 0) {
                IOFree(subsecs, subsecCap * sizeof(RtlSubsection));
            }
            return -1;
        }
        totalLen += rc;
    }

    if (totalLen <= 0 || subsecCount == 0) {
        RTLog("No matching v2 firmware subsections found for rom_version=0x%02x key_id=0x%02x\n",
              romVersion, keyId);
        if (subsecs && subsecCap > 0) {
            IOFree(subsecs, subsecCap * sizeof(RtlSubsection));
        }
        return -1;
    }

    uint8_t *buf = (uint8_t *)IOMalloc((uint32_t)totalLen);
    if (!buf) {
        if (subsecs && subsecCap > 0) {
            IOFree(subsecs, subsecCap * sizeof(RtlSubsection));
        }
        return -1;
    }

    uint32_t offset = 0;
    for (u32 i = 0; i < subsecCount; i++) {
        memcpy(buf + offset, subsecs[i].data, subsecs[i].len);
        offset += subsecs[i].len;
    }

    if (subsecs && subsecCap > 0) {
        IOFree(subsecs, subsecCap * sizeof(RtlSubsection));
    }

    *outBuf = buf;
    *outBufAllocSize = (uint32_t)totalLen;
    return (int)offset;
}

int BtRealtek::parseFirmwareBuffer(const RtlIdTableEntry *icInfo,
                                   uint8_t romVersion,
                                   uint8_t keyId,
                                   const uint8_t *fwData,
                                   uint32_t fwLen,
                                   int *outProjectId,
                                   uint8_t **outBuf,
                                   uint32_t *outBufAllocSize)
{
    static const u8 kExtensionSig[4] = { 0x51, 0x04, 0xfd, 0x77 };
    static const struct {
        __u16 lmp_subver;
        __u8  id;
    } kProjectIdToLmpSubver[] = {
        { RTL_ROM_LMP_8723A,  0 },
        { RTL_ROM_LMP_8723B,  1 },
        { RTL_ROM_LMP_8821A,  2 },
        { RTL_ROM_LMP_8761A,  3 },
        { RTL_ROM_LMP_8703B,  7 },
        { RTL_ROM_LMP_8822B,  8 },
        { RTL_ROM_LMP_8723B,  9 },  /* 8723D */
        { RTL_ROM_LMP_8821A, 10 },  /* 8821C */
        { RTL_ROM_LMP_8822B, 13 },  /* 8822C */
        { RTL_ROM_LMP_8761A, 14 },  /* 8761B */
        { RTL_ROM_LMP_8852A, 18 },  /* 8852A */
        { RTL_ROM_LMP_8852A, 20 },  /* 8852B */
        { RTL_ROM_LMP_8852A, 25 },  /* 8852C */
        { RTL_ROM_LMP_8851B, 36 },  /* 8851B */
        { RTL_ROM_LMP_8922A, 44 },  /* 8922A */
        { RTL_ROM_LMP_8852A, 47 },  /* 8852BT */
        { RTL_ROM_LMP_8761A, 51 },  /* 8761C */
    };

    if (!icInfo || !fwData || fwLen <= 8 || !outBuf || !outBufAllocSize) {
        return -1;
    }

    size_t hdrSize = 0;
    bool isV2 = false;
    if (memcmp(fwData, RTL_EPATCH_SIGNATURE, 8) == 0) {
        hdrSize = sizeof(RtlEpatchHeader);
        isV2 = false;
    } else if (memcmp(fwData, RTL_EPATCH_SIGNATURE_V2, 8) == 0) {
        hdrSize = sizeof(RtlEpatchHeaderV2);
        isV2 = true;
    } else {
        RTLog("Unknown firmware signature\n");
        return -1;
    }

    size_t minSize = hdrSize + sizeof(kExtensionSig) + 3;
    if (fwLen < minSize) {
        return -1;
    }

    const uint8_t *fwptr = fwData + fwLen - sizeof(kExtensionSig);
    if (memcmp(fwptr, kExtensionSig, sizeof(kExtensionSig)) != 0) {
        RTLog("Extension section signature mismatch\n");
        return -1;
    }

    int projectId = -1;
    while (fwptr >= fwData + hdrSize + 3) {
        u8 opcode = *--fwptr;
        u8 length = *--fwptr;
        u8 data   = *--fwptr;

        if (opcode == 0xff) {
            break;
        }
        if (length == 0) {
            RTLog("Found extension instruction with length 0\n");
            return -1;
        }
        if (opcode == 0 && length == 1) {
            projectId = data;
            break;
        }
        if ((size_t)(fwptr - fwData) < length) {
            break;
        }
        fwptr -= length;
    }

    if (projectId < 0) {
        RTLog("Failed to find project_id instruction in firmware tail\n");
        return -1;
    }

    size_t idx = 0;
    for (; idx < ARRAY_SIZE(kProjectIdToLmpSubver); idx++) {
        if (projectId == kProjectIdToLmpSubver[idx].id) {
            break;
        }
    }
    if (idx >= ARRAY_SIZE(kProjectIdToLmpSubver)) {
        RTLog("Unknown project_id %d\n", projectId);
        return -1;
    }
    if (icInfo->lmp_subver != kProjectIdToLmpSubver[idx].lmp_subver) {
        RTLog("Firmware project_id %d is for lmp_subver 0x%04x, device is 0x%04x\n",
              projectId, kProjectIdToLmpSubver[idx].lmp_subver, icInfo->lmp_subver);
        return -1;
    }

    if (outProjectId) {
        *outProjectId = projectId;
    }

    if (isV2) {
        return parseFirmwareV2(romVersion, keyId, fwData, fwLen, outBuf, outBufAllocSize);
    }

    const RtlEpatchHeader *epatchInfo = (const RtlEpatchHeader *)fwData;
    u16 numPatches = le16_to_cpu(epatchInfo->num_patches);
    RTLog("EPatch v1 fw_version=0x%08x, num_patches=%u\n",
          le32_to_cpu(epatchInfo->fw_version), numPatches);

    minSize += 8 * (size_t)numPatches;
    if (fwLen < minSize) {
        return -1;
    }

    const uint8_t *chipIdBase      = fwData + sizeof(RtlEpatchHeader);
    const uint8_t *patchLengthBase = chipIdBase + (sizeof(u16) * numPatches);
    const uint8_t *patchOffsetBase = patchLengthBase + (sizeof(u16) * numPatches);

    u32 patchOffset = 0;
    u16 patchLength = 0;
    for (u16 i = 0; i < numPatches; i++) {
        u16 chipId = get_unaligned_le16(chipIdBase + (i * sizeof(u16)));
        if (chipId == (u16)(romVersion + 1)) {
            patchLength = get_unaligned_le16(patchLengthBase + (i * sizeof(u16)));
            patchOffset = get_unaligned_le32(patchOffsetBase + (i * sizeof(u32)));
            break;
        }
    }

    if (!patchOffset) {
        RTLog("Did not find v1 patch for rom_version=0x%02x (chip_id=%u)\n",
              romVersion, romVersion + 1);
        return -1;
    }

    if (patchLength < sizeof(epatchInfo->fw_version) ||
        patchOffset > fwLen ||
        patchLength > fwLen - patchOffset) {
        RTLog("Invalid v1 patch bounds (offset=0x%x, len=0x%x, fwLen=0x%x)\n",
              patchOffset, patchLength, fwLen);
        return -1;
    }

    uint8_t *buf = (uint8_t *)IOMalloc(patchLength);
    if (!buf) {
        return -1;
    }

    memcpy(buf, fwData + patchOffset, patchLength - 4);
    memcpy(buf + patchLength - 4, &epatchInfo->fw_version, 4);

    *outBuf = buf;
    *outBufAllocSize = patchLength;
    return (int)patchLength;
}

const RtlIdTableEntry *BtRealtek::matchIC(u16 lmpSubver, u16 hciRev, u8 hciVer, u8 hciBus, u8 chipType)
{
    for (size_t i = 0; i < ARRAY_SIZE(kIcIdTable); i++) {
        if ((kIcIdTable[i].match_flags & IC_MATCH_FL_LMPSUBV) &&
            (kIcIdTable[i].lmp_subver != lmpSubver)) {
            continue;
        }
        if ((kIcIdTable[i].match_flags & IC_MATCH_FL_HCIREV) &&
            (kIcIdTable[i].hci_rev != hciRev)) {
            continue;
        }
        if ((kIcIdTable[i].match_flags & IC_MATCH_FL_HCIVER) &&
            (kIcIdTable[i].hci_ver != hciVer) &&
            (kIcIdTable[i].hci_ver != 0)) {
            continue;
        }
        if ((kIcIdTable[i].match_flags & IC_MATCH_FL_HCIBUS) &&
            (kIcIdTable[i].hci_bus != hciBus)) {
            continue;
        }
        if ((kIcIdTable[i].match_flags & IC_MATCH_FL_CHIP_TYPE) &&
            (kIcIdTable[i].chip_type != chipType)) {
            continue;
        }
        return &kIcIdTable[i];
    }
    return NULL;
}

bool BtRealtek::initWithDevice(IOService *client, IOUSBHostDevice *dev)
{
    if (!super::init()) {
        return false;
    }
    if (const auto *desc = dev->getDeviceDescriptor()) {
        m_vendor = USBToHost16(desc->idVendor);
        m_product = USBToHost16(desc->idProduct);
    }
    m_pUSBDeviceController = new USBDeviceController();
    if (!m_pUSBDeviceController) {
        return false;
    }
    if (!m_pUSBDeviceController->init(client, dev)) {
        OSSafeReleaseNULL(m_pUSBDeviceController);
        return false;
    }
    if (!m_pUSBDeviceController->initConfiguration()) {
        OSSafeReleaseNULL(m_pUSBDeviceController);
        return false;
    }
    if (!m_pUSBDeviceController->findInterface()) {
        OSSafeReleaseNULL(m_pUSBDeviceController);
        return false;
    }
    if (!m_pUSBDeviceController->findPipes()) {
        OSSafeReleaseNULL(m_pUSBDeviceController);
        return false;
    }
    return true;
}

void BtRealtek::free()
{
    OSSafeReleaseNULL(m_pUSBDeviceController);
    super::free();
}

bool BtRealtek::sendHCISyncCmdComplete(uint16_t opcode,
                                       const void *param,
                                       uint8_t paramLen,
                                       void *respPayload,
                                       uint32_t respBufSize,
                                       uint32_t *respPayloadLen,
                                       uint32_t timeout)
{
    uint8_t cmdBuf[CMD_BUF_MAX_SIZE];
    bzero(cmdBuf, sizeof(cmdBuf));

    HciCommandHdr *cmd = (HciCommandHdr *)cmdBuf;
    cmd->opcode = cpu_to_le16(opcode);
    cmd->len    = paramLen;
    if (param && paramLen > 0) {
        memcpy(cmd->data, param, paramLen);
    }

    IOReturn ret = m_pUSBDeviceController->sendHCIRequest(cmd, timeout);
    if (ret != kIOReturnSuccess) {
        RTLog("sendHCIRequest(0x%04x) failed: %s (0x%x)\n",
              opcode, m_pUSBDeviceController->stringFromReturn(ret), ret);
        return false;
    }

    uint8_t evtBuf[CMD_BUF_MAX_SIZE];
    for (int attempt = 0; attempt < 16; attempt++) {
        uint32_t actLen = 0;
        bzero(evtBuf, sizeof(evtBuf));
        ret = m_pUSBDeviceController->interruptPipeRead(evtBuf, sizeof(evtBuf), &actLen, timeout);
        if (ret != kIOReturnSuccess) {
            RTLog("interruptPipeRead(0x%04x) failed: %s (0x%x)\n",
                  opcode, m_pUSBDeviceController->stringFromReturn(ret), ret);
            return false;
        }
        if (actLen >= HCI_EVENT_HDR_SIZE + sizeof(HciCmdStatus) &&
            evtBuf[0] == HCI_EV_CMD_STATUS) {
            const HciCmdStatus *cs = (const HciCmdStatus *)(evtBuf + HCI_EVENT_HDR_SIZE);
            if (le16_to_cpu(cs->opcode) == opcode && cs->status != 0) {
                RTLog("Command Status error for opcode 0x%04x: status=0x%02x\n",
                      opcode, cs->status);
                return false;
            }
            continue;
        }
        if (actLen < HCI_CMD_COMPLETE_HDR_SIZE) {
            continue;
        }
        const HciResponse *resp = (const HciResponse *)evtBuf;
        if (resp->evt.evt != HCI_EV_CMD_COMPLETE) {
            continue;
        }
        if (le16_to_cpu(resp->opcode) != opcode) {
            continue;
        }

        uint32_t payloadLen = actLen - HCI_CMD_COMPLETE_HDR_SIZE;
        if (respPayload && respBufSize > 0) {
            memcpy(respPayload, resp->data, min(payloadLen, respBufSize));
        }
        if (respPayloadLen) {
            *respPayloadLen = payloadLen;
        }
        return true;
    }

    RTLog("Did not receive matching Command Complete for opcode 0x%04x\n", opcode);
    return false;
}

bool BtRealtek::readLocalVersion(HciRpReadLocalVersion *ver)
{
    uint32_t payloadLen = 0;
    HciRpReadLocalVersion tmp {};
    if (!sendHCISyncCmdComplete(HCI_OP_READ_LOCAL_VERSION, NULL, 0,
                                &tmp, sizeof(tmp), &payloadLen, HCI_INIT_TIMEOUT)) {
        return false;
    }
    if (payloadLen != sizeof(HciRpReadLocalVersion) || tmp.status != 0) {
        RTLog("HCI_OP_READ_LOCAL_VERSION invalid response (len=%u, status=0x%02x)\n",
              payloadLen, tmp.status);
        return false;
    }
    if (ver) {
        *ver = tmp;
    }
    return true;
}

bool BtRealtek::readRomVersion(uint8_t *version)
{
    uint32_t payloadLen = 0;
    RtlRomVersionEvt evt {};
    if (!sendHCISyncCmdComplete(HCI_OP_RTL_READ_ROM_VERSION, NULL, 0,
                                &evt, sizeof(evt), &payloadLen, HCI_INIT_TIMEOUT)) {
        RTLog("Read ROM version (0xfc6d) failed\n");
        return false;
    }
    if (payloadLen != sizeof(evt) || evt.status != 0) {
        RTLog("Read ROM version event mismatch (len=%u, status=0x%02x)\n",
              payloadLen, evt.status);
        return false;
    }
    RTLog("ROM version status=0x%02x version=0x%02x\n", evt.status, evt.version);
    if (version) {
        *version = evt.version;
    }
    return true;
}

bool BtRealtek::vendorReadReg16(const RtlVendorCmd &cmd, uint8_t regVal[2])
{
    uint32_t payloadLen = 0;
    uint8_t resp[4] = {0};
    if (!sendHCISyncCmdComplete(HCI_OP_RTL_READ_REG16, &cmd, sizeof(cmd),
                                resp, sizeof(resp), &payloadLen, HCI_CMD_TIMEOUT)) {
        return false;
    }
    if (payloadLen != 3 || resp[0] != 0) {
        return false;
    }
    if (regVal) {
        memcpy(regVal, resp + 1, 2);
    }
    return true;
}

bool BtRealtek::readChipType(uint8_t *type)
{
    static const uint8_t kChipTypeCmd[5] = { 0x00, 0x94, 0xa0, 0x00, 0xb0 };
    uint32_t payloadLen = 0;
    RtlChipTypeEvt evt {};
    if (!sendHCISyncCmdComplete(HCI_OP_RTL_READ_REG16, kChipTypeCmd, sizeof(kChipTypeCmd),
                                &evt, sizeof(evt), &payloadLen, HCI_INIT_TIMEOUT)) {
        RTLog("Read chip type failed\n");
        return false;
    }
    if (payloadLen < sizeof(evt) || evt.status != 0) {
        RTLog("Read chip type event invalid (len=%u, status=0x%02x)\n", payloadLen, evt.status);
        return false;
    }
    RTLog("Chip type status=0x%02x type=0x%02x\n", evt.status, evt.type);
    if (type) {
        *type = evt.type & 0x0f;
    }
    return true;
}

bool BtRealtek::sendDropFirmware()
{
    HciCommandHdr cmd;
    cmd.opcode = cpu_to_le16(HCI_OP_RTL_DROP_FW);
    cmd.len    = 0;
    IOReturn ret = m_pUSBDeviceController->sendHCIRequest(&cmd, HCI_INIT_TIMEOUT);
    if (ret != kIOReturnSuccess) {
        RTLog("Sending drop_fw (0xfc66) failed: %s (0x%x)\n",
              m_pUSBDeviceController->stringFromReturn(ret), ret);
        return false;
    }
    IOSleep(200);
    return true;
}

OSData *BtRealtek::requestFirmwareData(const char *fwName, bool noWarn)
{
    const struct FwDesc *desc = findFWDescByName(fwName);
    if (!desc) {
        if (!noWarn) {
            RTLog("Firmware resource not found: %s\n", fwName);
        }
        return NULL;
    }
    OSData *data = decompressFWDesc(desc);
    if (!data) {
        RTLog("Failed to decompress firmware resource: %s\n", fwName);
        return NULL;
    }
    RTLog("Loaded embedded resource %s (%u bytes)\n", fwName, data->getLength());
    return data;
}

bool BtRealtek::downloadFirmware(const uint8_t *data, uint32_t fwLen)
{
    if (!data || fwLen == 0) {
        return false;
    }

    int fragNum = (int)(fwLen / RTL_FRAG_LEN) + 1;
    int fragLen = RTL_FRAG_LEN;
    int j = 0;

    RtlDownloadCmd dlCmd;
    for (int i = 0; i < fragNum; i++) {
        bzero(&dlCmd, sizeof(dlCmd));
        dlCmd.index = (u8)(j++);
        if (dlCmd.index == 0x7f) {
            j = 1;
        }
        if (i == (fragNum - 1)) {
            dlCmd.index |= 0x80; /* final fragment marker */
            fragLen = (int)(fwLen % RTL_FRAG_LEN);
        }
        if (fragLen > 0) {
            memcpy(dlCmd.data, data, (size_t)fragLen);
        }

        RtlDownloadResponse dlResp {};
        uint32_t respLen = 0;
        if (!sendHCISyncCmdComplete(HCI_OP_RTL_DOWNLOAD_FW,
                                    &dlCmd,
                                    (uint8_t)(fragLen + 1),
                                    &dlResp,
                                    sizeof(dlResp),
                                    &respLen,
                                    HCI_INIT_TIMEOUT)) {
            RTLog("Download firmware chunk %d/%d (index=0x%02x) failed\n",
                  i + 1, fragNum, dlCmd.index);
            return false;
        }
        if (respLen != sizeof(dlResp) || dlResp.status != 0) {
            RTLog("Download firmware response error at chunk %d/%d (len=%u, status=0x%02x)\n",
                  i + 1, fragNum, respLen, dlResp.status);
            return false;
        }

        data += fragLen;
    }

    HciRpReadLocalVersion ver {};
    if (!readLocalVersion(&ver)) {
        RTLog("Post-download Read Local Version failed\n");
        return false;
    }
    RTLog("Firmware operational! New version: hci_rev=0x%04x lmp_subver=0x%04x\n",
          le16_to_cpu(ver.hci_rev), le16_to_cpu(ver.lmp_subver));
    m_hciAfter = le16_to_cpu(ver.hci_rev);
    m_lmpAfter = le16_to_cpu(ver.lmp_subver);
    m_uploadConfirmed = true;
    return true;
}

void BtRealtek::publishUploadInfo(IOService *service) const
{
    if (m_vendor != 0x0bda || m_product != 0xc822)
        return;
    service->setProperty("RTBTBuild", RTBT_OMIT_EMPTY_CONFIG ? "B-skip-empty" : "A-control");
    service->setProperty("RTBTUploadConfirmed", m_uploadConfirmed);
    if (!m_uploadConfirmed)
        return;
    service->setProperty("RTBTHCIRevision", m_hciAfter, 16);
    service->setProperty("RTBTLMPSubversion", m_lmpAfter, 16);
    if (m_projectId < 0)
        return;
    service->setProperty("RTBTProjectID", (uint32_t)m_projectId, 32);
    service->setProperty("RTBTPatchBytes", m_patchBytes, 32);
    service->setProperty("RTBTConfigAvailable", m_cfgAvailable, 32);
    service->setProperty("RTBTConfigSent", m_cfgSent, 32);
    service->setProperty("RTBTUploadBytes", m_patchBytes + m_cfgSent, 32);
}

bool BtRealtek::setupRtl8723a(OSData *fwData)
{
    uint32_t fwLen = fwData->getLength();
    const uint8_t *fwBytes = (const uint8_t *)fwData->getBytesNoCopy();
    if (fwLen < 8) {
        return false;
    }
    if (memcmp(fwBytes, RTL_EPATCH_SIGNATURE, 8) == 0) {
        RTLog("Unexpected EPATCH signature in RTL8723A firmware\n");
        return false;
    }
    return downloadFirmware(fwBytes, fwLen);
}

bool BtRealtek::setupRtl8723b(OSData *fwData, OSData *cfgData)
{
    uint8_t *parsedBuf = NULL;
    uint32_t parsedAllocSize = 0;

    int parsedLen = parseFirmwareBuffer(m_icInfo,
                                        m_romVersion,
                                        m_keyId,
                                        (const uint8_t *)fwData->getBytesNoCopy(),
                                        fwData->getLength(),
                                        &m_projectId,
                                        &parsedBuf,
                                        &parsedAllocSize);
    if (parsedLen <= 0 || !parsedBuf) {
        RTLog("Firmware parsing failed\n");
        return false;
    }

    uint32_t cfgLen = cfgData ? cfgData->getLength() : 0;
    m_patchBytes = (uint32_t)parsedLen;
    m_cfgAvailable = cfgLen;
    if (RTBT::omitConfig(m_vendor, m_product, m_romVersion, m_projectId,
                         m_icInfo->config_needed,
                         cfgData ? (const uint8_t *)cfgData->getBytesNoCopy() : nullptr, cfgLen))
        cfgLen = 0;
    m_cfgSent = cfgLen;
    uint32_t totalLen = (uint32_t)parsedLen + cfgLen;
    uint8_t *uploadBuf = parsedBuf;
    uint32_t uploadAllocSize = parsedAllocSize;

    if (cfgLen > 0) {
        uint8_t *combined = (uint8_t *)IOMalloc(totalLen);
        if (!combined) {
            IOFree(parsedBuf, parsedAllocSize);
            return false;
        }
        memcpy(combined, parsedBuf, (size_t)parsedLen);
        memcpy(combined + parsedLen, cfgData->getBytesNoCopy(), cfgLen);
        IOFree(parsedBuf, parsedAllocSize);
        uploadBuf = combined;
        uploadAllocSize = totalLen;
    }

    RTLog("Uploading firmware payload (patch=%d bytes, cfg=%u bytes, total=%u bytes)\n",
          parsedLen, cfgLen, totalLen);

    bool ok = downloadFirmware(uploadBuf, totalLen);
    IOFree(uploadBuf, uploadAllocSize);
    return ok;
}

bool BtRealtek::setup()
{
    bool droppedFw = false;
    u8 regVal[2] = {0};
    u16 hciRev = 0;
    u16 lmpSubver = 0;
    u8 hciVer = 0;
    u8 lmpVer = 0;
    u8 chipType = 0;

check_version:
    m_icInfo = NULL;

    // Optional vendor reg16 probe for 8822E detection (gracefully skipped if unsupported by older chips)
    if (vendorReadReg16(kRtlChipSubver, regVal)) {
        u16 regSubver = get_unaligned_le16(regVal);
        if (regSubver == RTL_ROM_LMP_8822B && vendorReadReg16(kRtlChipRev, regVal)) {
            u16 regRev = get_unaligned_le16(regVal);
            if (regRev == 0x000e) {
                hciVer = 0x0c;
                lmpVer = 0x0c;
                hciRev = regRev;
                lmpSubver = regSubver;
                m_icInfo = matchIC(lmpSubver, hciRev, hciVer, HCI_USB, chipType);
                goto version_checked;
            }
        }
    }

    {
        HciRpReadLocalVersion ver {};
        if (!readLocalVersion(&ver)) {
            RTLog("Initial Read Local Version failed\n");
            return false;
        }
        hciVer    = ver.hci_ver;
        hciRev    = le16_to_cpu(ver.hci_rev);
        lmpVer    = ver.lmp_ver;
        lmpSubver = le16_to_cpu(ver.lmp_subver);
    }

    if (lmpSubver == RTL_ROM_LMP_8703B) {
        if (!readChipType(&chipType)) {
            return false;
        }
    }

    m_icInfo = matchIC(lmpSubver, hciRev, hciVer, HCI_USB, chipType);

version_checked:
    RTLog("Examining controller: hci_ver=0x%02x hci_rev=0x%04x lmp_ver=0x%02x lmp_subver=0x%04x\n",
          hciVer, hciRev, lmpVer, lmpSubver);

    if (!m_icInfo && !droppedFw) {
        droppedFw = true;
        RTLog("Unmatched lmp_subver=0x%04x (stale firmware likely active), dropping firmware via 0xfc66...\n",
              lmpSubver);
        if (!sendDropFirmware()) {
            return false;
        }
        goto check_version;
    }

    if (!m_icInfo) {
        RTLog("No matching ROM entry for lmp_subver=0x%04x hci_rev=0x%04x; assuming no upload needed\n",
              lmpSubver, hciRev);
        snprintf(m_loadedFwName, sizeof(m_loadedFwName), "stock-0x%04x", lmpSubver);
        return true;
    }

    RTLog("Matched Realtek IC: %s\n", m_icInfo->hw_info);

    m_romVersion = 0;
    if (m_icInfo->has_rom_version) {
        if (!readRomVersion(&m_romVersion)) {
            return false;
        }
    }

    m_keyId = 0;
    if (vendorReadReg16(kRtlSecProj, regVal)) {
        m_keyId = regVal[0];
        RTLog("Security key_id=%u\n", m_keyId);
    }

    OSData *fwData = NULL;
    char fwFileName[64] = {0};

    if (lmpSubver == RTL_ROM_LMP_8852A && hciRev == 0x000c) {
        snprintf(fwFileName, sizeof(fwFileName), "%s_v2.bin", m_icInfo->fw_name);
        fwData = requestFirmwareData(fwFileName, true);
    }
    if (!fwData) {
        snprintf(fwFileName, sizeof(fwFileName), "%s.bin", m_icInfo->fw_name);
        fwData = requestFirmwareData(fwFileName, false);
    }
    if (!fwData) {
        RTLog("Required firmware %s not found\n", fwFileName);
        return false;
    }
    snprintf(m_loadedFwName, sizeof(m_loadedFwName), "%s", fwFileName);

    OSData *cfgData = NULL;
    if (m_icInfo->cfg_name && m_keyId == 0) {
        char cfgFileName[64] = {0};
        snprintf(cfgFileName, sizeof(cfgFileName), "%s.bin", m_icInfo->cfg_name);
        cfgData = requestFirmwareData(cfgFileName, !m_icInfo->config_needed);
        if (!cfgData && m_icInfo->config_needed) {
            RTLog("Mandatory config %s not found\n", cfgFileName);
            OSSafeReleaseNULL(fwData);
            return false;
        }
    }

    bool ok = false;
    switch (m_icInfo->lmp_subver) {
        case RTL_ROM_LMP_8723A:
            ok = setupRtl8723a(fwData);
            break;
        case RTL_ROM_LMP_8723B:
        case RTL_ROM_LMP_8821A:
        case RTL_ROM_LMP_8761A:
        case RTL_ROM_LMP_8822B:
        case RTL_ROM_LMP_8852A:
        case RTL_ROM_LMP_8703B:
        case RTL_ROM_LMP_8851B:
        case RTL_ROM_LMP_8922A:
            ok = setupRtl8723b(fwData, cfgData);
            break;
        default:
            RTLog("Assuming no firmware upload needed for lmp_subver=0x%04x\n", m_icInfo->lmp_subver);
            ok = true;
            break;
    }

    OSSafeReleaseNULL(fwData);
    OSSafeReleaseNULL(cfgData);
    return ok;
}

bool BtRealtek::shutdown()
{
    return sendHCISyncCmdComplete(HCI_OP_RESET, NULL, 0, NULL, 0, NULL, HCI_CMD_TIMEOUT);
}
