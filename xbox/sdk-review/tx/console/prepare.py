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

s=(root/'src/network/nic/nic.cpp').read_text()
def replace(needle,repl):
 global s
 assert s.count(needle)==1,needle
 s=s.replace(needle,repl)
replace('namespace xodk::network::nic {','''extern "C" { unsigned nIsr,nGuard,nMasked,unpaired,delaySamples[8192],guardSamples[2048],maskedSamples[2048]; }
static volatile unsigned stamp;
static volatile bool pendingSample,inside,overlap;
namespace xodk::network::nic {''')
replace('    DisableInterrupts();\n    KeInsertQueueDpc', '''    if(pendingSample) ++unpaired;
    stamp=unsigned(KeQueryPerformanceCounter());
    overlap=inside;
    pendingSample=true;
    DisableInterrupts();
    KeInsertQueueDpc''')
replace('    HandleInterrupts();\n    EnableInterrupts();','''    const unsigned elapsed=unsigned(KeQueryPerformanceCounter())-stamp;
    if(!pendingSample) ++unpaired;
    pendingSample=false;
    if(nIsr<8192) delaySamples[nIsr]=elapsed;
    ++nIsr;
    if(overlap){if(nMasked<2048)maskedSamples[nMasked]=elapsed; ++nMasked;}
    HandleInterrupts();
    EnableInterrupts();''')
replace('    const KIRQL previous = KeRaiseIrqlToDpcLevel();','''    const KIRQL previous = KeRaiseIrqlToDpcLevel();
    inside=true;
    const unsigned t0=unsigned(KeQueryPerformanceCounter());''')
replace('    KfLowerIrql(previous);','''    const unsigned dt=unsigned(KeQueryPerformanceCounter())-t0;
    inside=false;
    if(nGuard<2048) guardSamples[nGuard]=dt;
    ++nGuard;
    KfLowerIrql(previous);''')
Path('timed.cpp').write_text(s,newline='\n')
