// SPDX-License-Identifier: GPL-2.0-or-later
// Use only in a disposable test directory on an idle Xbox or guest. A marker proves that the installed title ran.
#include <cstdio>
#include <xodk/title/title.h>

int main()
{
  if (FILE* marker = fopen("D:\\ran.ok", "wb"))
  {
    fputs("Omega owned XISO booted", marker);
    fclose(marker);
  }
  xodk_title_reboot();
}
