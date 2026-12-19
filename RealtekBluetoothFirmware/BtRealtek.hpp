//
//  BtRealtek.hpp
//  RealtekBluetoothFirmware
//
//  Created by Nguyen12345tt on 2026/12/06.
//  Copyright © 2026 Nguyen12345tt. All rights reserved.
//
//  Based on the IntelBluetoothFirmware skeleton by zxystd <zxystd@foxmail.com> & lshbluesky,
//  and Realtek Bluetooth USB definitions from Linux drivers/bluetooth/btrtl.h.
//  SPDX-License-Identifier: GPL-3.0-only
//

#ifndef BtRealtek_hpp
#define BtRealtek_hpp

#include <libkern/c++/OSObject.h>
#include <libkern/c++/OSData.h>
#include <libkern/libkern.h>

#include "USBDeviceController.hpp"
#include "Hci.h"
#include "linux.h"

#define RTL_FRAG_LEN                    252
#define RTL_EPATCH_SIGNATURE            "Realtech"
#define RTL_EPATCH_SIGNATURE_V2         "RTBTCore"
#define RTL_CONFIG_MAGIC                0x8723ab55

#define RTL_ROM_LMP_8703B               0x8703
#define RTL_ROM_LMP_8723A               0x1200
#define RTL_ROM_LMP_8723B               0x8723
#define RTL_ROM_LMP_8821A               0x8821
#define RTL_ROM_LMP_8761A               0x8761
#define RTL_ROM_LMP_8822B               0x8822
#define RTL_ROM_LMP_8852A               0x8852
#define RTL_ROM_LMP_8851B               0x8851
#define RTL_ROM_LMP_8922A               0x8922

#define RTL_CHIP_8723CS_CG              3
#define RTL_CHIP_8723CS_VF              4
#define RTL_CHIP_8723CS_XX              5

#define RTL_PATCH_SNIPPETS              0x01
#define RTL_PATCH_DUMMY_HEADER          0x02
#define RTL_PATCH_SECURITY_HEADER       0x03

#define IC_MATCH_FL_LMPSUBV             (1 << 0)
#define IC_MATCH_FL_HCIREV              (1 << 1)
#define IC_MATCH_FL_HCIVER              (1 << 2)
#define IC_MATCH_FL_HCIBUS              (1 << 3)
#define IC_MATCH_FL_CHIP_TYPE           (1 << 4)

struct RtlChipTypeEvt {
    __u8 status;
    __u8 type;
} __attribute__((packed));

struct RtlDownloadCmd {
    __u8 index;
    __u8 data[RTL_FRAG_LEN];
} __attribute__((packed));

struct RtlDownloadResponse {
    __u8 status;
    __u8 index;
} __attribute__((packed));

struct RtlRomVersionEvt {
    __u8 status;
    __u8 version;
} __attribute__((packed));

struct RtlEpatchHeader {
    __u8  signature[8];
    __le32 fw_version;
    __le16 num_patches;
} __attribute__((packed));

struct RtlEpatchHeaderV2 {
    __u8  signature[8];
    __u8  fw_version[8];
    __le32 num_sections;
} __attribute__((packed));

struct RtlSection {
    __le32 opcode;
    __le32 len;
    __u8   data[];
} __attribute__((packed));

struct RtlSectionHdr {
    __le16 num;
    __le16 reserved;
} __attribute__((packed));

struct RtlCommonSubsec {
    __u8  eco;
    __u8  prio;
    __u8  cb[2];
    __le32 len;
    __u8  data[];
} __attribute__((packed));

struct RtlSecHdr {
    __u8  eco;
    __u8  prio;
    __u8  key_id;
    __u8  reserved;
    __le32 len;
    __u8  data[];
} __attribute__((packed));

struct RtlVendorCmd {
    __u8 param[5];
} __attribute__((packed));

struct RtlSubsection {
    u32 opcode;
    u32 len;
    u8  prio;
    const u8 *data;
};

struct RtlIovec {
    const u8 *data;
    u32 len;
};

struct RtlIdTableEntry {
    __u16 match_flags;
    __u16 lmp_subver;
    __u16 hci_rev;
    __u8  hci_ver;
    __u8  hci_bus;
    __u8  chip_type;
    bool  config_needed;
    bool  has_rom_version;
    bool  has_msft_ext;
    const char *fw_name;
    const char *cfg_name;
    const char *hw_info;
};

class BtRealtek : public OSObject {
    OSDeclareDefaultStructors(BtRealtek)

public:
    virtual bool initWithDevice(IOService *client, IOUSBHostDevice *dev);
    virtual void free() override;

    bool setup();
    bool shutdown();

    const char *getFirmwareName() const { return m_loadedFwName; }
    const char *getHwInfo() const { return m_icInfo ? m_icInfo->hw_info : "unknown"; }
    uint8_t getRomVersion() const { return m_romVersion; }
    void publishUploadInfo(IOService *service) const;

    static int parseFirmwareBuffer(const RtlIdTableEntry *icInfo,
                                   uint8_t romVersion,
                                   uint8_t keyId,
                                   const uint8_t *fwData,
                                   uint32_t fwLen,
                                   int *outProjectId,
                                   uint8_t **outBuf,
                                   uint32_t *outBufAllocSize);

private:
    static const RtlIdTableEntry *matchIC(u16 lmpSubver, u16 hciRev, u8 hciVer, u8 hciBus, u8 chipType);

    bool sendHCISyncCmdComplete(uint16_t opcode,
                                const void *param,
                                uint8_t paramLen,
                                void *respPayload,
                                uint32_t respBufSize,
                                uint32_t *respPayloadLen,
                                uint32_t timeout);

    bool readLocalVersion(HciRpReadLocalVersion *ver);
    bool readRomVersion(uint8_t *version);
    bool vendorReadReg16(const RtlVendorCmd &cmd, uint8_t regVal[2]);
    bool readChipType(uint8_t *type);
    bool sendDropFirmware();

    OSData *requestFirmwareData(const char *fwName, bool noWarn = false);

    bool setupRtl8723a(OSData *fwData);
    bool setupRtl8723b(OSData *fwData, OSData *cfgData);
    bool downloadFirmware(const uint8_t *data, uint32_t fwLen);

    USBDeviceController *m_pUSBDeviceController {NULL};
    const RtlIdTableEntry *m_icInfo {NULL};
    uint8_t m_romVersion {0};
    uint8_t m_keyId {0};
    int m_projectId {-1};
    uint16_t m_vendor {0}, m_product {0};
    uint16_t m_hciAfter {0}, m_lmpAfter {0};
    uint32_t m_patchBytes {0}, m_cfgAvailable {0}, m_cfgSent {0};
    bool m_uploadConfirmed {false};
    char m_loadedFwName[64] {0};
};

#endif /* BtRealtek_hpp */
