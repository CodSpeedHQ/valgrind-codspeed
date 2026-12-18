
/*--------------------------------------------------------------------*/
/*--- A /proc/cpuinfo that matches the CPU the client sees.        ---*/
/*---                                            pub_core_cpuinfo.h ---*/
/*--------------------------------------------------------------------*/

/*
   This file is part of Valgrind, a dynamic binary instrumentation
   framework.

   This program is free software; you can redistribute it and/or
   modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation; either version 3 of the
   License, or (at your option) any later version.

   This program is distributed in the hope that it will be useful, but
   WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program; if not, see <http://www.gnu.org/licenses/>.

   The GNU General Public License is contained in the file COPYING.
*/

#ifndef __PUB_CORE_CPUINFO_H
#define __PUB_CORE_CPUINFO_H

#include "pub_core_basics.h"      // VG_ macro

//--------------------------------------------------------------------
// PURPOSE: Builds the /proc/cpuinfo that the client reads, so that it
// lists only the CPU features the client sees.
//--------------------------------------------------------------------

/* Writes a copy of the host's /proc/cpuinfo whose feature list and CPU
   identification match what the client sees, and returns the fd of the
   (already unlinked) file.  Returns -1 on platforms that need no copy,
   or if the copy can't be made.  Call after the client auxv is set up. */
extern Int VG_(make_fake_cpuinfo_fd) ( void );

#endif   // __PUB_CORE_CPUINFO_H

/*--------------------------------------------------------------------*/
/*--- end                                                          ---*/
/*--------------------------------------------------------------------*/
