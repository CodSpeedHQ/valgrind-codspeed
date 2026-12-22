
include $(top_srcdir)/Makefile.tool-tests.am

SUBDIRS = .
DIST_SUBDIRS = .

dist_noinst_SCRIPTS = filter_stderr filter_inline make_capped_true

EXTRA_DIST = \
	ann1.post.exp ann1.stderr.exp ann1.vgtest \
	ann2.post.exp ann2.stderr.exp ann2.vgtest \
	clreq.vgtest clreq.stderr.exp \
	register_desc.vgtest register_desc.stderr.exp register_desc.post.exp \
	register_desc_threads.vgtest register_desc_threads.stderr.exp \
	register_desc_threads.post.exp \
	allow_file_caps.vgtest allow_file_caps.stderr.exp \
	allow_file_caps.stdout.exp \
	allow_file_caps_refused.vgtest allow_file_caps_refused.stderr.exp \
	allow_file_caps_refused.stdout.exp \
	prctl_get_auxv.vgtest prctl_get_auxv.stderr.exp \
	prctl_get_auxv.stdout.exp \
	deterministic_rng.vgtest deterministic_rng.stderr.exp \
	deterministic_rng.stdout.exp \
	find_debuginfo.vgtest find_debuginfo.stderr.exp find_debuginfo.post.exp \
	runtime_obj_skip_py.vgtest runtime_obj_skip_py.stderr.exp runtime_obj_skip_py.post.exp \
	runtime_obj_skip_py.py runtime_obj_skip_py_shim.c \
	runtime_obj_skip_c.vgtest runtime_obj_skip_c.stderr.exp runtime_obj_skip_c.post.exp \
	runtime_obj_skip_c.c runtime_obj_skip_c_lib.c \
	runtime_obj_skip_underflow.vgtest runtime_obj_skip_underflow.stderr.exp runtime_obj_skip_underflow.post.exp \
	runtime_obj_skip_underflow.c runtime_obj_skip_underflow_lib.c \
	bug497723.stderr.exp bug497723.post.exp bug497723.vgtest \
	simwork1.vgtest simwork1.stdout.exp simwork1.stderr.exp \
	simwork2.vgtest simwork2.stdout.exp simwork2.stderr.exp \
	simwork3.vgtest simwork3.stdout.exp simwork3.stderr.exp \
	simwork-both.vgtest simwork-both.stdout.exp simwork-both.stderr.exp \
	simwork-branch.vgtest simwork-branch.stdout.exp simwork-branch.stderr.exp \
	simwork-cache.vgtest simwork-cache.stdout.exp simwork-cache.stderr.exp \
	notpower2.vgtest notpower2.stderr.exp \
	notpower2-wb.vgtest notpower2-wb.stderr.exp \
	notpower2-hwpref.vgtest notpower2-hwpref.stderr.exp \
	notpower2-use.vgtest notpower2-use.stderr.exp \
	threads.vgtest threads.stderr.exp \
	threads-use.vgtest threads-use.stderr.exp \
	syscall_thread_attribution.vgtest syscall_thread_attribution.stderr.exp \
	syscall_thread_attribution.post.exp syscall_thread_attribution_check.pl \
	find-source.vgtest find-source.stderr.exp find-source.post.exp \
	inline-samefile.vgtest inline-samefile.stderr.exp inline-samefile.stdout.exp inline-samefile.post.exp \
	inline-crossfile.vgtest inline-crossfile.stderr.exp inline-crossfile.stdout.exp inline-crossfile.post.exp \
	inline-crossfile-helper1.h inline-crossfile-helper2.h filter_inline \
	rep_bulk.c rep_bulk.vgtest rep_bulk_legacy.vgtest \
	rep_bulk.post.exp rep_bulk_legacy.post.exp rep_bulk_check.pl \
	rep_bulk.stderr.exp rep_bulk_legacy.stderr.exp \
	debuginfo_strings.c debuginfo_strings_check.pl \
	debuginfo_strings.vgtest debuginfo_strings.stderr.exp debuginfo_strings.post.exp \
	debuginfo_strings_zlib.vgtest debuginfo_strings_zlib.stderr.exp debuginfo_strings_zlib.post.exp \
	debuginfo_strings_zlib_gnu.vgtest debuginfo_strings_zlib_gnu.stderr.exp debuginfo_strings_zlib_gnu.post.exp \
	debuginfo_strings_zstd.vgtest debuginfo_strings_zstd.stderr.exp debuginfo_strings_zstd.post.exp \
	debuginfo_inline_names.vgtest debuginfo_inline_names.stderr.exp \
	debuginfo_inline_names.stdout.exp debuginfo_inline_names.post.exp \
	cycledecode_cache.vgtest cycledecode_cache.stderr.exp \
	cycledecode_cache.stdout.exp \
	dedup_hash.vgtest dedup_hash.stderr.exp dedup_hash.stdout.exp

check_PROGRAMS = clreq register_desc register_desc_threads find_debuginfo simwork threads inline-samefile inline-crossfile runtime_obj_skip_c runtime_obj_skip_underflow deterministic_rng rep_bulk debuginfo_strings \
	cycledecode_cache dedup_hash debuginfo_inline_names syscall_thread_attribution
if HAVE_PR_GET_AUXV
check_PROGRAMS += prctl_get_auxv
endif

debuginfo_strings_CFLAGS = $(AM_CFLAGS) -g -O0
debuginfo_inline_names_CFLAGS = $(AM_CFLAGS) -O2 -g

AM_CFLAGS   += $(AM_FLAG_M3264_PRI)
AM_CXXFLAGS += $(AM_FLAG_M3264_PRI)

# Inline tests need -O2 to enable inlining and -g for debug info
inline_samefile_CFLAGS = $(AM_CFLAGS) -O2 -g
inline_crossfile_CFLAGS = $(AM_CFLAGS) -O2 -g

# Keep the measured part free of avoidable stack traffic: inline asm cases
# with the pointers already in registers.
rep_bulk_CFLAGS = $(AM_CFLAGS) -O2

# Unit test of the decode cache: includes ../cycledecode.c and links the same
# Capstone as the tool, through a libc-backed bridge of its own.
cycledecode_cache_CPPFLAGS = $(AM_CPPFLAGS) -I$(top_srcdir)/callgrind
cycledecode_cache_CFLAGS = $(AM_CFLAGS) -O2 @CAPSTONE_CFLAGS@ @CODSPEED_C_STD@
cycledecode_cache_LDADD = @CAPSTONE_LIBS@

# Unit test of the dedup pool key hash: includes m_deduppoolalloc.c and the
# modules it uses, with libc-backed stand-ins for the core functions.
dedup_hash_CFLAGS = $(AM_CFLAGS) -O2

threads_LDADD = -lpthread
syscall_thread_attribution_CFLAGS = $(AM_CFLAGS) -O2 -g
syscall_thread_attribution_LDADD = -lpthread
deterministic_rng_LDADD = -lpthread
register_desc_threads_LDADD = -lpthread
syscall_thread_attribution_CFLAGS = $(AM_CFLAGS) -O2 -g
syscall_thread_attribution_LDADD = -lpthread

# Shim loaded by runtime_obj_skip_py.py via ctypes. Built unconditionally;
# the test's prereq skips it if the .so is missing.
check_DATA = runtime_obj_skip_py_shim.so runtime_obj_skip_c_lib.so runtime_obj_skip_underflow_lib.so \
	debuginfo_strings_zlib debuginfo_strings_zlib_gnu debuginfo_strings_zstd

# debuginfo_strings with its debug sections compressed in each format.
# objcopy, not -gz: current ld writes -gz=zlib-gnu debug sections
# uncompressed. Binutils without zstd support cannot write the zstd copy;
# its test's prereq then skips it.
debuginfo_strings_zlib: debuginfo_strings
	objcopy --compress-debug-sections=zlib $< $@ 2>/dev/null || rm -f $@
debuginfo_strings_zlib_gnu: debuginfo_strings
	objcopy --compress-debug-sections=zlib-gnu $< $@ 2>/dev/null || rm -f $@
debuginfo_strings_zstd: debuginfo_strings
	objcopy --compress-debug-sections=zstd $< $@ 2>/dev/null || rm -f $@

runtime_obj_skip_py_shim.so: runtime_obj_skip_py_shim.c
	$(CC) -shared -fPIC -O2 -I$(top_srcdir) -I$(top_srcdir)/include \
	    $< -o $@

# Shared lib for the runtime_obj_skip_c test. Lives in a separate ELF
# so the main binary can register its path for runtime obj-skip.
runtime_obj_skip_c_lib.so: runtime_obj_skip_c_lib.c
	$(CC) -shared -fPIC -O2 -I$(top_srcdir) -I$(top_srcdir)/include \
	    $< -o $@

runtime_obj_skip_c_LDADD = -l:runtime_obj_skip_c_lib.so -ldl
runtime_obj_skip_c_LDFLAGS = $(AM_LDFLAGS) -L. -Wl,-rpath,'$$ORIGIN'
runtime_obj_skip_c_DEPENDENCIES = runtime_obj_skip_c_lib.so

# Shared lib for the runtime_obj_skip_underflow test.
runtime_obj_skip_underflow_lib.so: runtime_obj_skip_underflow_lib.c
	$(CC) -shared -fPIC -O2 -I$(top_srcdir) -I$(top_srcdir)/include \
	    $< -o $@

runtime_obj_skip_underflow_LDADD = -l:runtime_obj_skip_underflow_lib.so -ldl
runtime_obj_skip_underflow_LDFLAGS = $(AM_LDFLAGS) -L. -Wl,-rpath,'$$ORIGIN'
runtime_obj_skip_underflow_DEPENDENCIES = runtime_obj_skip_underflow_lib.so

CLEANFILES = runtime_obj_skip_py_shim.so runtime_obj_skip_c_lib.so runtime_obj_skip_underflow_lib.so \
	debuginfo_strings_zlib debuginfo_strings_zlib_gnu debuginfo_strings_zstd
