/* Debuginfo image reader: coregrind/m_debuginfo/image.c, through the same
 * cursor API the DWARF readers use. */

#include "pub_core_basics.h"
#include "pub_core_libcassert.h"
#include "pub_core_libcbase.h"

#include "priv_image.h"
#include "priv_misc.h"

#include "vgbench.h"

vgb_image* vgb_image_open(const char* path)
{
   return (vgb_image*)ML_(img_from_local_file)(path);
}

void vgb_image_close(vgb_image* img) { ML_(img_done)((DiImage*)img); }

uint64_t vgb_image_mark_compressed(vgb_image* img,
                                   uint64_t   off,
                                   uint64_t   size_c,
                                   uint64_t   size_d,
                                   uint32_t   type)
{
   return ML_(img_mark_compressed_part)((DiImage*)img, off, size_c, size_d,
                                        type);
}

uint64_t vgb_image_read_uleb128(vgb_image* img, uint64_t off, uint64_t len)
{
   DiCursor c   = mk_DiCursor((DiImage*)img, off);
   DiCursor end = mk_DiCursor((DiImage*)img, off + len);
   uint64_t sum = 0;

   /* Same loop as step_ULEB128 in readdwarf3.c. */
   while (ML_(cur_cmpLT)(c, end)) {
      ULong v     = 0;
      UInt  shift = 0;
      UChar byte;
      do {
         byte = ML_(cur_step_UChar)(&c);
         v |= ((ULong)(byte & 0x7f)) << shift;
         shift += 7;
      } while ((byte & 0x80) && shift < 64 && ML_(cur_cmpLT)(c, end));
      sum += v;
   }
   return sum;
}

uint64_t vgb_image_read_scalars(vgb_image* img,
                                uint64_t   off,
                                uint64_t   len,
                                uint32_t   width)
{
   DiCursor c   = mk_DiCursor((DiImage*)img, off);
   DiCursor end = mk_DiCursor((DiImage*)img, off + len - width + 1);
   uint64_t sum = 0;

   switch (width) {
   case 1:
      while (ML_(cur_cmpLT)(c, end))
         sum += ML_(cur_step_UChar)(&c);
      break;
   case 2:
      while (ML_(cur_cmpLT)(c, end))
         sum += ML_(cur_step_UShort)(&c);
      break;
   case 4:
      while (ML_(cur_cmpLT)(c, end))
         sum += ML_(cur_step_UInt)(&c);
      break;
   case 8:
      while (ML_(cur_cmpLT)(c, end))
         sum += ML_(cur_step_ULong)(&c);
      break;
   default:
      vg_assert(0);
   }
   return sum;
}

uint64_t vgb_image_read_blocks(vgb_image* img,
                               uint64_t   off,
                               uint64_t   len,
                               uint32_t   block)
{
   static UChar buf[1 << 16];
   vg_assert(block <= sizeof buf);

   DiCursor c   = mk_DiCursor((DiImage*)img, off);
   DiCursor end = mk_DiCursor((DiImage*)img, off + len - block + 1);
   uint64_t sum = 0;
   while (ML_(cur_cmpLT)(c, end)) {
      ML_(cur_step_get)(buf, &c, block);
      sum += buf[0] + buf[block - 1];
   }
   return sum;
}

uint64_t vgb_image_strlen_all(vgb_image* img, uint64_t off, uint64_t len)
{
   uint64_t n = 0;
   for (DiOffT p = off; p < off + len; n++)
      p += ML_(img_strlen)((DiImage*)img, p) + 1;
   return n;
}

uint64_t vgb_image_strdup_all(vgb_image* img, uint64_t off, uint64_t len)
{
   uint64_t total = 0;
   for (DiOffT p = off; p < off + len;) {
      HChar* s = ML_(img_strdup)((DiImage*)img, "vgb.image.strdup", p);
      SizeT  n = VG_(strlen)(s);
      ML_(dinfo_free)(s);
      total += n;
      p += n + 1;
   }
   return total;
}
