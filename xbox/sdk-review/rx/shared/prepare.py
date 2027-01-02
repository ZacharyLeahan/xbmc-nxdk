# SPDX-License-Identifier: MIT
# Copyright (c) 2027 Zach Leahan
"""Keep the original XODK notices, mock and checks. Replace xemu status and exit only."""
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
Path("shared.cpp").write_text(s,newline='\n')
