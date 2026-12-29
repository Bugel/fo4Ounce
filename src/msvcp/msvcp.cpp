// msvcp110: the iostreams, locales and small pieces of Microsoft's C++ library that the game imports, compiled for ARM from the 2012 headers and library sources
// (tools/msvcp.py), so that the class layouts and virtual tables are the ones the game's own inlined code expects. What those sources leave to Windows is in C.
#define _DEFINE_EXCEPTION_MEMBER_FUNCTIONS
#define _EXCEPTION_INLINE
#include <exception>
#include <new>
#include <stdexcept>
#include <functional>
#include <xutility>
#include <streambuf>
#include <ios>
#include <istream>
#include <ostream>
#include <iomanip>
#include <fstream>
#include <xlocale>
#include <xlocnum>
#include <../crt/src/ios.cpp>
#include <../crt/src/locale0.cpp>
#include <../crt/src/syserror.cpp>
extern "C" void f4_lockit(int kind, int take); extern "C" unsigned f4_random(void); extern "C" int f4_uncaught(void); extern "C" void f4_wait(unsigned ms); extern "C" unsigned f4_scheduler_id(void);

_STD_BEGIN
_Lockit::_Lockit() : _Locktype(0) { f4_lockit(0, 1); }
_Lockit::_Lockit(int k) : _Locktype(k) { f4_lockit(k, 1); }
_Lockit::~_Lockit() _NOEXCEPT { f4_lockit(_Locktype, 0); }
void _Xbad_alloc() { throw bad_alloc(); }
void _Xinvalid_argument(const char *t) { throw invalid_argument(t); }
void _Xlength_error(const char *t) { throw length_error(t); }
void _Xout_of_range(const char *t) { throw out_of_range(t); }
void _Xoverflow_error(const char *t) { throw overflow_error(t); }
void _Xruntime_error(const char *t) { throw runtime_error(t); }
void _Xbad_function_call() { throw bad_function_call(); }
unsigned int _Random_device(); unsigned int _Random_device() { return f4_random(); }
bool uncaught_exception() { return f4_uncaught() != 0; }
FILE *_Fiopen(const char *name, ios_base::openmode mode, int share)
{
    static const struct { int mode; const char *text; } modes[] = {{ios_base::in, "r"}, {ios_base::out, "w"}, {ios_base::out | ios_base::trunc, "w"}, {ios_base::out | ios_base::app, "a"}, {ios_base::in | ios_base::out, "r+"}, {ios_base::in | ios_base::out | ios_base::trunc, "w+"}, {ios_base::in | ios_base::out | ios_base::app, "a+"}};
    if (mode & ios_base::_Nocreate) mode |= ios_base::in; if (mode & ios_base::app) mode |= ios_base::out; int want = mode & ~(ios_base::ate | ios_base::_Nocreate | ios_base::_Noreplace | ios_base::binary);
    for (int i = 0; i < 7; i++) if (modes[i].mode == want) {
        char t[4]; strcpy(t, modes[i].text); if (mode & ios_base::binary) strcat(t, "b"); FILE *f;
        if (mode & ios_base::_Noreplace && mode & (ios_base::out | ios_base::app) && (f = _fsopen(name, "r", share))) { fclose(f); return 0; }
        f = _fsopen(name, t, share); if (f && mode & ios_base::ate && fseek(f, 0, SEEK_END)) { fclose(f); return 0; } return f;
    }
    return 0;
}
_Smanip<streamsize> setw(streamsize);
static void set_width(ios_base &s, streamsize n) { s.width(n); }
_Smanip<streamsize> setw(streamsize n) { return _Smanip<streamsize>(&set_width, n); }
template class basic_streambuf<char>; template class basic_ios<char>; template class basic_ostream<char>; template class basic_istream<char>; template class basic_iostream<char>;
 template class codecvt<char, char, _Mbstatet>;
bad_cast::bad_cast(const char *t) : exception(t) {}
bad_cast::bad_cast(const bad_cast &o) : exception(o) {}
bad_cast::~bad_cast() _NOEXCEPT {}
void locale::_Locimp::_Locimp_ctor(_Locimp *me, const _Locimp &from) { _BEGIN_LOCK(_LOCK_LOCALE) if (me->_Facetcount) { me->_Facetvec = (facet **)malloc(me->_Facetcount * sizeof(facet *)); if (!me->_Facetvec) _Xbad_alloc(); for (size_t i = 0; i < me->_Facetcount; i++) if ((me->_Facetvec[i] = from._Facetvec[i])) me->_Facetvec[i]->_Incref(); } _END_LOCK() }   // facets are made on first use: a copy starts with those there are
_STD_END

// what the facets ask of the C library: the "C" locale
void *operator new(size_t n) { void *p = malloc(n ? n : 1); if (!p) std::_Xbad_alloc(); return p; }
void *operator new[](size_t n) { return operator new(n); }
void operator delete(void *p) { free(p); }
void operator delete[](void *p) { free(p); }
void _Atexit(void (__cdecl *)()) {}   // the global locale is not taken down at the end
extern "C" {
static short classes[256]; static bool classes_made;
_Ctypevec _Getctype()
{
    if (!classes_made) { for (int c = 0; c < 128; c++) classes[c] = (c >= 'A' && c <= 'Z' ? _UPPER | (c <= 'F' ? _HEX : 0) : 0) | (c >= 'a' && c <= 'z' ? _LOWER | (c <= 'f' ? _HEX : 0) : 0) | (c >= '0' && c <= '9' ? _DIGIT | _HEX : 0) | (c == ' ' ? _SPACE | _BLANK : c >= 9 && c <= 13 ? _SPACE | _CONTROL : c < 32 || c == 127 ? _CONTROL : 0) | (c > 32 && c < 127 && !(c >= '0' && c <= '9') && !((c | 32) >= 'a' && (c | 32) <= 'z') ? _PUNCT : 0); classes_made = true; }
    _Ctypevec v; memset(&v, 0, sizeof v); v._Table = classes; return v;
}
_Cvtvec _Getcvt() { _Cvtvec v; memset(&v, 0, sizeof v); return v; }
int _Tolower(int c, const _Ctypevec *) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
int _Toupper(int c, const _Ctypevec *) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
double f4_number(const char *, char **, int single, long tens, int *err); long long f4_integer(const char *, char **, int base, int kind, int *err);
double _Stodx(const char *s, char **e, long tens, int *err) { return f4_number(s, e, 0, tens, err); }
long double _Stoldx(const char *s, char **e, long tens, int *err) { return f4_number(s, e, 0, tens, err); }
float _Stofx(const char *s, char **e, long tens, int *err) { return (float)f4_number(s, e, 1, tens, err); }
long _Stolx(const char *s, char **e, int base, int *err) { return (long)f4_integer(s, e, base, 0, err); }
unsigned long _Stoulx(const char *s, char **e, int base, int *err) { return (unsigned long)f4_integer(s, e, base, 1, err); }
long long _Stollx(const char *s, char **e, int base, int *err) { return f4_integer(s, e, base, 2, err); }
unsigned long long _Stoullx(const char *s, char **e, int base, int *err) { return (unsigned long long)f4_integer(s, e, base, 3, err); }
}

namespace Concurrency { void wait(unsigned int ms); void wait(unsigned int ms) { f4_wait(ms); } namespace details { class _CurrentScheduler { public: static unsigned int _Id(); }; unsigned int _CurrentScheduler::_Id() { return f4_scheduler_id(); } } }

// The game asks for these inline members as functions too.
extern "C" void f4_use(const void *); template<class T> static void keep(T f) { f4_use(&f); }
extern "C" void f4_keep_members(void *o)
{
    using namespace std; keep<void (_Container_base0::*)()>(&_Container_base0::_Orphan_all); keep<void (_Container_base0::*)(_Container_base0 &)>(&_Container_base0::_Swap_all); keep<void (_Container_base12::*)()>(&_Container_base12::_Orphan_all); ((_Container_base12 *)o)->~_Container_base12();
    typedef bool (ios_base::*question)() const; keep<question>(&ios_base::eof); keep<question>(&ios_base::good); keep<question>(&ios_base::bad); keep<question>(&ios_base::operator!); keep<ios_base::fmtflags (ios_base::*)() const>(&ios_base::flags); keep<streamsize (ios_base::*)() const>(&ios_base::width); keep<streamsize (ios_base::*)(streamsize)>(&ios_base::width);
    new (o) locale::id(7); size_t n = *(locale::id *)o; f4_use(&n); keep<bool (codecvt_base::*)() const>(&codecvt_base::always_noconv); keep<ostream &(*)(ostream &)>(&endl);
}
