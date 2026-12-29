// In front of every C++ file: for tools/repair.py. Visual C++ lets a temporary bind to a reference that is not const.
#pragma once
template<class T> static __forceinline T& f4_ref(T&& v) { return (T&)v; }
// Stands in a class of which it is not clear how it is deleted (see repair.py): stops with a message, src/f4_unclear.c.
extern "C" void f4_unclear_delete(void*);
template<class T> struct f4_none; template<int N> struct f4_none_n;   // never defined
// repair.py's helpers: the type of a parameter, a constructor called for an object that is there, `operator delete' of a class that may have none
template<int N, class F> struct f4_param; template<class R, class A, class... B> struct f4_param<0, R(A, B...)> { typedef A type; };
template<int N, class R, class A, class... B> struct f4_param<N, R(A, B...)> { typedef typename f4_param<N - 1, R(B...)>::type type; };
struct f4_here {}; inline void* __cdecl operator new(decltype(sizeof 0), void* p, f4_here) throw() { return p; } inline void __cdecl operator delete(void*, void*, f4_here) throw() {}
template<class T, class P> __forceinline auto f4_delete_(P* p, int) -> decltype(T::operator delete(p)) { T::operator delete(p); }
template<class T, class P> __forceinline void f4_delete_(P* p, long) { ::operator delete((void*)p); }
template<class T, class P> __forceinline void f4_delete(P* p) { f4_delete_<T>(p, 0); }
template<class T> struct f4_plain { typedef T type; }; template<class T> struct f4_plain<const T> { typedef T type; }; template<class T> struct f4_plain<T&> : f4_plain<T> {}; template<class T> struct f4_plain<T&&> : f4_plain<T> {};
// a pointer that is told apart by __restrict only
template<class T> __forceinline T*& f4_loose(T* __restrict& p) { return (T*&)p; }
template<class T> struct f4_element { typedef T type; }; template<class T, int N> struct f4_element<T[N]> { typedef const T* type; };
template<class T> __forceinline T** f4_loose2(T* __restrict* p) { return (T**)p; }
