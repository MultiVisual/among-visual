// Thin helpers over the public IL2CPP API exported by GameAssembly.dll. Nothing here changes game code.
#pragma once
#include "common.h"
#include <cstring>

typedef void Class; typedef void Method; typedef void Field; typedef void Obj;
#define IL2CPP_API(X) \
    X(void*, il2cpp_domain_get) \
    X(void**, il2cpp_domain_get_assemblies, void*, size_t*) \
    X(void*, il2cpp_assembly_get_image, void*) \
    X(void*, il2cpp_thread_current) \
    X(Class*, il2cpp_class_from_name, void*, const char*, const char*) \
    X(Class*, il2cpp_class_get_parent, Class*) \
    X(Class*, il2cpp_class_get_nested_types, Class*, void**) \
    X(void*, il2cpp_class_get_methods, Class*, void**) \
    X(const char*, il2cpp_method_get_name, Method*) \
    X(unsigned, il2cpp_method_get_param_count, Method*) \
    X(void*, il2cpp_method_get_param, Method*, unsigned) \
    X(char*, il2cpp_type_get_name, void*) \
    X(void, il2cpp_free, void*) \
    X(Field*, il2cpp_class_get_field_from_name, Class*, const char*) \
    X(size_t, il2cpp_field_get_offset, Field*) \
    X(void, il2cpp_field_static_get_value, Field*, void*) \
    X(Obj*, il2cpp_runtime_invoke, Method*, void*, void**, Obj**) \
    X(void*, il2cpp_object_unbox, Obj*) \
    X(void*, il2cpp_resolve_icall, const char*) \
    X(Class*, il2cpp_object_get_class, Obj*) \
    X(const char*, il2cpp_class_get_name, Class*) \
    X(void*, il2cpp_class_get_type, Class*) \
    X(Obj*, il2cpp_type_get_object, void*) \
    X(Obj*, il2cpp_object_new, Class*) \
    X(Obj*, il2cpp_array_new, Class*, size_t) \
    X(Obj*, il2cpp_string_new, const char*) \
    X(unsigned, il2cpp_gchandle_new, Obj*, bool) \
    X(void, il2cpp_gchandle_free, unsigned)

#define X(r, n, ...) typedef r (*n##_t)(__VA_ARGS__); inline n##_t n;
IL2CPP_API(X)
#undef X

// Every lookup is reported, so a game update shows up as a readable line instead of a crash.
typedef void (*SymbolReport)(const char* kind, const std::string& name, bool found);
inline SymbolReport g_report;
inline int g_missing;
inline void Found(const char* kind, const std::string& name, bool ok) {
    if (g_report) g_report(kind, name, ok);
    if (!ok) { g_missing++; Log("missing %s %s", kind, name.c_str()); }
}

inline bool ApiLoad(HMODULE game) {
    bool ok = game != nullptr;
#define X(r, n, ...) n = game ? (n##_t)GetProcAddress(game, #n) : nullptr; if (!n) { ok = false; Log("missing export %s", #n); }
    IL2CPP_API(X)
#undef X
    return ok;
}

inline Class* FindClass(const char* ns, const char* name) {
    size_t n = 0;
    Class* k = nullptr;
    void** a = il2cpp_domain_get_assemblies(il2cpp_domain_get(), &n);
    for (size_t i = 0; i < n && !k; i++) k = il2cpp_class_from_name(il2cpp_assembly_get_image(a[i]), ns, name);
    Found("class", std::string(ns) + (*ns ? "." : "") + name, k != nullptr);
    return k;
}
inline Method* FindMethod(Class* k, const char* owner, const char* name, std::vector<const char*> types = {}) {
    Method* got = nullptr;
    std::string full = std::string(owner) + "." + name + "(";
    for (size_t i = 0; i < types.size(); i++) full += std::string(i ? ", " : "") + types[i];
    full += ")";
    for (Class* c = k; c && !got; c = il2cpp_class_get_parent(c)) {
        void* it = nullptr;
        while (Method* m = il2cpp_class_get_methods(c, &it)) {
            if (strcmp(il2cpp_method_get_name(m), name) || il2cpp_method_get_param_count(m) != types.size()) continue;
            bool ok = true;
            for (unsigned i = 0; ok && i < types.size(); i++) {
                char* t = il2cpp_type_get_name(il2cpp_method_get_param(m, i));
                ok = !strcmp(t, types[i]);
                il2cpp_free(t);
            }
            if (ok) { got = m; break; }
        }
    }
    Found("method", full, got != nullptr);
    return got;
}
inline Field* FindField(Class* k, const char* owner, const char* name) {
    Field* f = k ? il2cpp_class_get_field_from_name(k, name) : nullptr;
    Found("field", std::string(owner) + "." + name, f != nullptr);
    return f;
}
inline size_t Off(Class* k, const char* owner, const char* name) { Field* f = FindField(k, owner, name); return f ? il2cpp_field_get_offset(f) : 0; }

inline size_t NestedOff(Class* k, const char* inner, const char* name) {   // a field of a class that lives inside another one
    void* it = nullptr; Class* c = nullptr;
    while (k && (c = il2cpp_class_get_nested_types(k, &it))) if (!strcmp(il2cpp_class_get_name(c), inner)) break;
    return Off(c, inner, name);
}

inline Obj* Invoke(Method* m, void* self = nullptr, void** args = nullptr) {
    if (!m) return nullptr;
    Obj* ex = nullptr;
    Obj* r = il2cpp_runtime_invoke(m, self, args, &ex);
    if (ex) { static int logged; if (logged++ < 20) Log("exception in %s", il2cpp_method_get_name(m)); return nullptr; }
    return r;
}
template <class T> inline T Unbox(Obj* b, T def) { return b ? *(T*)il2cpp_object_unbox(b) : def; }
inline Obj* StaticObj(Field* f) { Obj* o = nullptr; if (f) il2cpp_field_static_get_value(f, &o); return o; }
template <class T> inline T At(Obj* o, size_t off, T def = T()) { return o && off ? *(T*)((char*)o + off) : def; }
inline bool Alive(Obj* o) { return o && *(void**)((char*)o + 0x10); }   // UnityEngine.Object.m_CachedPtr is zero once destroyed
inline Obj* AliveAt(Obj* o, size_t off) { Obj* r = At<Obj*>(o, off); return Alive(r) ? r : nullptr; }
inline std::wstring Str(Obj* s) { return s ? std::wstring((wchar_t*)((char*)s + 0x14), *(int*)((char*)s + 0x10)) : std::wstring(); }

// System.Collections.Generic.List<reference>
inline int ListCount(Obj* l) { return l ? *(int*)((char*)l + 0x18) : 0; }
inline Obj* ListItem(Obj* l, int i) { Obj* a = *(Obj**)((char*)l + 0x10); return a && i < *(int*)((char*)a + 0x18) ? *(Obj**)((char*)a + 0x20 + (size_t)i * 8) : nullptr; }
