#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Run the production parser and upload loop with a mock USB transport, offline."""
import hashlib
from pathlib import Path
import plistlib
import subprocess
import zlib

root = Path(__file__).resolve().parents[1]
src = root / "RealtekBluetoothFirmware"
out = root / "build" / "tests"
out.mkdir(parents=True, exist_ok=True)
firmware = (src / "fw/rtl8822cu_fw.bin").read_bytes()
config = (src / "fw/rtl8822cu_config.bin").read_bytes()
assert hashlib.sha256(firmware).hexdigest() == "bb8b1221b62749baebfa3e60271d6d90b1db5e3a480e3255be82c9fb58fe9577"
assert config == bytes.fromhex("55ab23870000")

def section(text, start, end):
    a = text.index(start)
    return text[a:text.index(end, a)]

header = (src / "BtRealtek.hpp").read_text()
code = (src / "BtRealtek.cpp").read_text()
stub = r"""
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <vector>
#include <fstream>
#include <iterator>
#include "UploadPolicy.hpp"
#include "Hci.h"
using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using __u8 = uint8_t;
using __u16 = uint16_t;
using __le16 = uint16_t;
using __le32 = uint32_t;
#define OSSwapLittleToHostInt16(x) (x)
#define OSSwapLittleToHostInt32(x) (x)
#define OSSwapHostToLittleInt16(x) (x)
#define OSSwapHostToLittleInt32(x) (x)
#define IOMalloc(n) malloc(n)
#define IOFree(p,n) free(p)
#define RTLog(...) ((void)0)
struct OSData {
    std::vector<u8> bytes;
    OSData(const char *name) {
        std::ifstream f(name, std::ios::binary);
        assert(f.good());
        bytes.assign(std::istreambuf_iterator<char>(f), {});
    }
    u32 getLength() const { return bytes.size(); }
    const u8 *getBytesNoCopy() const { return bytes.data(); }
};
"""
stub += section((src / 'linux.h').read_text(), '#ifndef ARRAY_SIZE', '#endif /* linux_h')
stub += section(header, '#define RTL_FRAG_LEN', 'class BtRealtek')
stub += r"""
struct BtRealtek {
    const RtlIdTableEntry *m_icInfo = nullptr;
    int m_projectId = -1;
    u8 m_romVersion = 3, m_keyId = 0;
    u16 m_vendor = 0x0bda, m_product = 0xc822, m_lmpAfter = 0, m_hciAfter = 0;
    u32 m_patchBytes = 0, m_cfgAvailable = 0, m_cfgSent = 0;
    bool m_uploadConfirmed = false, fail = false, finalSeen = false;
    std::vector<u8> wire;
    int packets = 0;
    static const RtlIdTableEntry *matchIC(u16,u16,u8,u8,u8);
    static int parseFirmwareBuffer(const RtlIdTableEntry*,u8,u8,const u8*,u32,int*,u8**,u32*);
    bool downloadFirmware(const u8*,u32);
    bool setupRtl8723b(OSData*,OSData*);
    bool readLocalVersion(HciRpReadLocalVersion *) { return finalSeen; }
    bool sendHCISyncCmdComplete(u16 opcode, RtlDownloadCmd *cmd, u8 n, RtlDownloadResponse *resp,
                                u32, u32 *len, u32) {
        assert(!finalSeen && opcode == HCI_OP_RTL_DOWNLOAD_FW && n >= 1 && n <= 253);
        if (fail) return false;
        assert((cmd->index & 127) == (packets == 0 ? 0 : 1 + (packets-1)%127));
        finalSeen = (cmd->index & 128) != 0;
        wire.insert(wire.end(),cmd->data,cmd->data+n-1);
        ++packets;
        *len = sizeof(*resp);
        resp->status = 0;
        return true;
    }
};
"""
stub += section(code, '#define IC_INFO', 'bool BtRealtek::initWithDevice')
stub += section(code, 'bool BtRealtek::downloadFirmware', 'void BtRealtek::publishUploadInfo')
stub += section(code, 'bool BtRealtek::setupRtl8723b', 'bool BtRealtek::setup()')
stub += r"""
int main(){
    OSData fw("fw/rtl8822cu_fw.bin"), cfg("fw/rtl8822cu_config.bin");
    const auto *ic=BtRealtek::matchIC(0x8822,0xc,0xa,HCI_USB,0);
    assert(ic && !ic->config_needed && !strcmp(ic->hw_info,"rtl8822cu"));
    for (int test=0; test<9; ++test) {
        BtRealtek d;
        auto entry=*ic;
        d.m_icInfo=&entry;
        OSData data=cfg;
        if(test==1) d.m_product=0xc823;
        if(test==2) d.m_vendor=0x1234;
        if(test==3) entry.config_needed=true;
        if(test==4) data.bytes.push_back(1);
        if(test==5) data.bytes[0]=0;
        if(test==6) data.bytes[4]=1;
        if(test==7) data.bytes.clear();
        if(test==8) d.fail=true;
        bool ok=d.setupRtl8723b(&fw,test==7 ? nullptr : &data);
        if(d.fail){assert(!ok && !d.m_uploadConfirmed);continue;}
        assert(ok && d.m_uploadConfirmed && d.m_projectId==13 && d.m_patchBytes==37268);
        std::vector<u8> expected(fw.bytes.begin()+40, fw.bytes.begin()+40+37268);
        assert(d.m_cfgAvailable==data.bytes.size());
        if(test!=0 || !RTBT_OMIT_EMPTY_CONFIG)
            expected.insert(expected.end(),data.bytes.begin(),data.bytes.end());
        assert(d.wire==expected && d.m_patchBytes+d.m_cfgSent==expected.size());
        if(test==0) printf("Mode %d project %d: %zu bytes, %d fragments, config %u\n",
            RTBT_OMIT_EMPTY_CONFIG,d.m_projectId,d.wire.size(),d.packets,d.m_cfgSent);
    }
    const auto *p=cfg.bytes.data();
    assert(!RTBT::omitConfig(0x0bda,0xc822,2,13,false,p,6));
    assert(!RTBT::omitConfig(0x0bda,0xc822,3,8,false,p,6));
    assert(!RTBT::omitConfig(0x0bda,0xc822,3,13,false,nullptr,6));
}
"""
(out / 'mock.cpp').write_text(stub)
for flag, variant in enumerate(('A-control','B-skip-empty')):
    exe = out / variant
    subprocess.run(['clang++','-std=c++17','-I',str(src),f'-DRTBT_OMIT_EMPTY_CONFIG={flag}',
                    str(out/'mock.cpp'),'-o',str(exe)], check=True)
    subprocess.run([str(exe)], cwd=src, check=True)
    bundle = root/'build'/variant/'Release/RealtekBluetoothFirmware.kext/Contents'
    plist = plistlib.loads((bundle/'Info.plist').read_bytes())
    assert plist['CFBundleIdentifier']=='com.realtek.RealtekBluetoothFirmware'
    assert any((p.get('idVendor'),p.get('idProduct'))==(0xbda,0xc822)
               for p in plist['IOKitPersonalities'].values())
    binary=(bundle/'MacOS'/plist['CFBundleExecutable']).read_bytes()
    assert variant.encode() in binary
    assert zlib.compress(firmware,9) in binary and zlib.compress(config,9) in binary
print("PASS: both kexts, USB IDs, resources, mock transfer bytes, guards and transfer failure")
