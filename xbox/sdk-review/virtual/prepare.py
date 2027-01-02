# SPDX-License-Identifier: MIT
# Copyright (c) 2027 Zach Leahan
"""Keep the original XODK notices, mock and checks. Replace status and exit. Add optional C interface controls."""
import os
from pathlib import Path

root = Path(os.environ["XODK_SOURCE"])
s=(root/'tests/nic_shared_card/main.cpp').read_text().replace('#include "test_status.hpp"','#include "receipt.hpp"').replace('namespace status = tests::status;','')
s=s.replace('status::Report(passed ? status::Verdict::PASS : status::Verdict::FAIL,','Log(')
s=s[:s.index('    status::Start')] + '''    Begin("shared");
    if (!SlotWasEmpty()) {
        Log("SKIP occupied slot\\n");
        End(false);
    }
    CheckStartAndMac();
    CheckSending();
    CheckReceiving();
    CheckStop();
    CheckFallBacks();
    CheckLwip();
    Log("shared failures=%d\\n", failures);
    End(failures == 0);
}
'''
if os.getenv("CHECK_C"):
    s='#include <xodk/network/network.h>\n'+s
    s=s.replace("    close(socketHandle);", """    close(socketHandle);
    EchoLink link;
    xodk_ipv4_address address{{192, 0, 2, 2}};
    Check(xodk_network_attach_virtual_interface(address, 24, 1280, SaveEcho, &link), "C attach");
    Check(!xodk_network_input_virtual_packet(nullptr, 0), "C refuses null");
    xodk_network_detach_virtual_interface();
    Check(xodk_network_attach_virtual_interface(address, 24, 1280, SaveEcho, &link), "C attach for shutdown");""")
    s=s.replace("    network::Shutdown();", """    network::Shutdown();
    Check(!xodk_network_attach_virtual_interface(address, 24, 1280, SaveEcho, &link), "C refuses stopped stack");
    xodk_network_detach_virtual_interface();""")
Path("shared.cpp").write_text(s,newline='\n')
