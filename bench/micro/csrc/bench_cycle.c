/* Cycle estimation: callgrind/cycledecode.c.
 *
 * Also the host replacement for callgrind/cycledecode_capstone.c, which
 * defines malloc/free and friends on top of Valgrind's allocator and cannot
 * be linked into a host process. Same Capstone handle and decode call, with
 * Capstone's default libc allocator. */

#include "cycledecode_capstone.h"
#include "vgbench.h"

static csh      handle;
static cs_insn* insn;

ClgCdInit clg_cs_bridge_init(void)
{
   if (insn)
      return CLG_CD_OK;
   if (cs_open(CLG_CS_ARCH, CLG_CS_MODE, &handle) != CS_ERR_OK)
      return CLG_CD_ERR_OPEN;
   if (cs_option(handle, CS_OPT_DETAIL, CS_OPT_ON) != CS_ERR_OK)
      return CLG_CD_ERR_DETAIL;
   insn = cs_malloc(handle);
   if (!insn)
      return CLG_CD_ERR_INSN_ALLOC;
   return CLG_CD_OK;
}

const cs_insn* clg_cs_bridge_decode(const unsigned char* bytes, unsigned len)
{
   const uint8_t* code = (const uint8_t*)bytes;
   size_t         size = len;
   uint64_t       addr = 0;

   if (!cs_disasm_iter(handle, &code, &size, &addr, insn))
      return 0;
   return insn;
}

int vgb_cycle_init(void)
{
   return clg_cycledecode_init() == CLG_CD_OK ? 0 : -1;
}

size_t
vgb_cycle_split(const uint8_t* code, size_t len, uint8_t* lens, size_t max)
{
   size_t n = 0;
   while (n < max && len > 0) {
      const cs_insn* in = clg_cs_bridge_decode(code, len);
      if (!in)
         break;
      lens[n++] = in->size;
      code += in->size;
      len -= in->size;
   }
   return n;
}

uint64_t vgb_cycle_cost_all(const uint8_t* code, const uint8_t* lens, size_t n)
{
   uint64_t total = 0;
   for (size_t i = 0; i < n; i++) {
      unsigned ct, cl;
      clg_cycle_cost(code, lens[i], &ct, &cl);
      total += ct + cl;
      code += lens[i];
   }
   return total;
}
