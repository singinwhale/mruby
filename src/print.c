/*
** print.c - Kernel#p, Kernel#print
**
** See Copyright Notice in mruby.h
*/

#include <mruby.h>
#include <mruby/string.h>
#include <mruby/variable.h>
#include <mruby/error.h>
#include <mruby/presym.h>
#include <string.h>
#if defined(_WIN32)
# include <windows.h>
# include <io.h>
#ifdef _MSC_VER
# define isatty(x) _isatty(x)
# define fileno(x) _fileno(x)
#endif
#else
# include <unistd.h>
#endif

#ifndef MRB_NO_STDIO
static void
printcstr(mrb_state *mrb, const char *str, size_t len, FILE *stream)
{
#if defined(_WIN32)
  if (isatty(fileno(stream))) {
    DWORD written;
    int wlen = MultiByteToWideChar(CP_UTF8, 0, str, (int)len, NULL, 0);
    wchar_t* utf16 = (wchar_t*)mrb_malloc(mrb, (wlen+1) * sizeof(wchar_t));
    if (MultiByteToWideChar(CP_UTF8, 0, str, (int)len, utf16, wlen) > 0) {
      utf16[wlen] = 0;
      WriteConsoleW(GetStdHandle(STD_OUTPUT_HANDLE),
                    utf16, (DWORD)wlen, &written, NULL);
    }
    mrb_free(mrb, utf16);
    return;
  }
#endif
  fwrite(str, (size_t)len, 1, stream);
}

static void
printstr(mrb_state *mrb, mrb_value obj, FILE *stream)
{
  if (!mrb_string_p(obj)) {
    obj = mrb_obj_as_string(mrb, obj);
  }
  printcstr(mrb, RSTRING_PTR(obj), RSTRING_LEN(obj), stream);
}

static void
printstrln(mrb_state *mrb, mrb_value obj, FILE *stream)
{
  printstr(mrb, obj, stream);
  printcstr(mrb, "\n", 1, stdout);
}

void
mrb_core_init_printabort(mrb_state *mrb)
{
  static const char *str = "Failed mruby core initialization";
  printcstr(mrb, str, strlen(str), stdout);
}

mrb_value
mrb_print_m(mrb_state *mrb, mrb_value self)
{
  mrb_int argc;
  mrb_value *argv;

  mrb_get_args(mrb, "*", &argv, &argc);
  for (mrb_int i=0; i<argc; i++) {
    printstr(mrb, mrb_obj_as_string(mrb, argv[i]), stdout);
  }
  if (isatty(fileno(stdout))) fflush(stdout);
  return mrb_nil_value();
}

MRB_API void
mrb_p(mrb_state *mrb, mrb_value obj)
{
  if (mrb_type(obj) == MRB_TT_EXCEPTION && mrb_obj_ptr(obj) == mrb->nomem_err) {
    static const char *str = "Out of memory\n";
    printcstr(mrb, str, strlen(str), stdout);
  }
  else {
    printstrln(mrb, mrb_inspect(mrb, obj), stdout);
  }
  if (isatty(fileno(stdout))) fflush(stdout);
}


MRB_API void
mrb_show_version(mrb_state *mrb)
{
  printstrln(mrb, mrb_const_get(mrb, mrb_obj_value(mrb->object_class), MRB_SYM(MRUBY_DESCRIPTION)), stdout);
}

MRB_API void
mrb_show_copyright(mrb_state *mrb)
{
  printstrln(mrb, mrb_const_get(mrb, mrb_obj_value(mrb->object_class), MRB_SYM(MRUBY_COPYRIGHT)), stdout);
}

#else
#include <string.h>

#ifndef stdout
#define stdout ((void*)0)
#define STDOUT_OVERRIDE
#endif

#ifndef stderr
#define stderr ((void*)1)
#define STDERR_OVERRIDE
#endif

MRB_API void (*print_str_hook)(const char *str, size_t len, int stream) = NULL;

/* Print an mruby value as a string */
MRB_API void
print_str_hooked(mrb_state *mrb, mrb_value obj, void* stream) {
	if (!mrb_string_p(obj)) {
		obj = mrb_obj_as_string(mrb, obj);
	}
	if (print_str_hook) {
		print_str_hook(RSTRING_PTR(obj), RSTRING_LEN(obj), (int)stream);
	}
}

MRB_API void
printcstr(mrb_state *mrb, const char *str, size_t len, void *stream) {
	if (print_str_hook) {
		print_str_hook(str, len, (int)stream);
	}
}

MRB_API void
printstr(mrb_state *mrb, mrb_value obj, void *stream) {
	if (!mrb_string_p(obj)) {
		obj = mrb_obj_as_string(mrb, obj);
	}
	printcstr(mrb, RSTRING_PTR(obj), RSTRING_LEN(obj), stream);
}

MRB_API void
printstrln(mrb_state *mrb, mrb_value obj, void *stream) { // NOLINT(clang-diagnostic-unused-function)
	printstr(mrb, obj, stream);
	printcstr(mrb, "\n", 1, stdout);
}

MRB_API void
mrb_core_init_printabort(mrb_state *mrb) {
	static const char str[] = "Failed mruby core initialization";
	printcstr(mrb, str, sizeof(str), stdout);
}

/* Kernel#print implementation */
MRB_API mrb_value
mrb_print_m(mrb_state *mrb, mrb_value self) {
	mrb_int argc;
	mrb_value *argv;

	mrb_get_args(mrb, "*", &argv, &argc);

	for (mrb_int i = 0; i < argc; i++) {
		mrb_value str = mrb_obj_as_string(mrb, argv[i]);
		const char *cstr = RSTRING_PTR(str);
		mrb_int len = RSTRING_LEN(str);
		printcstr(mrb, cstr, len, stdout);
	}

	return mrb_nil_value();
}

/* Kernel#p implementation - prints inspect() output */
MRB_API void
mrb_p(mrb_state *mrb, mrb_value obj) {
	if (mrb_type(obj) == MRB_TT_EXCEPTION && mrb_obj_ptr(obj) == mrb->nomem_err) {
		const char OOMstr[] = "Out of memory";
		printcstr(mrb, OOMstr, sizeof(OOMstr), stderr);
	} else {
		mrb_value inspected = mrb_inspect(mrb, obj);
		print_str_hooked(mrb, inspected, stdout);
	}
}

/* Show mruby version */
MRB_API void
mrb_show_version(mrb_state *mrb) {
	mrb_value desc = mrb_const_get(mrb, mrb_obj_value(mrb->object_class),
			mrb_intern_lit(mrb, "MRUBY_DESCRIPTION"));
	if (mrb_string_p(desc)) {
		print_str_hooked(mrb, desc, stdout);
	}
}

/* Show mruby copyright */
MRB_API void
mrb_show_copyright(mrb_state *mrb) {
	mrb_value copyright = mrb_const_get(mrb, mrb_obj_value(mrb->object_class),
			mrb_intern_lit(mrb, "MRUBY_COPYRIGHT"));
	if (mrb_string_p(copyright)) {
		print_str_hooked(mrb, copyright, stdout);
	}
}

#ifdef STDOUT_OVERRIDE
#undef stdout
#undef STDOUT_OVERRIDE
#endif

#ifdef STDERR_OVERRIDE
#undef stderr
#undef STDERR_OVERRIDE
#endif

#endif


MRB_API void
printcstr_z(mrb_state *mrb, const char *str, void *stream) {
	printcstr(mrb, str, strlen(str), stream);
}
