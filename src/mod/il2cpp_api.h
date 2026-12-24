#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "../common/logger.h"

namespace km {

// Opaque IL2CPP runtime types
struct Il2CppDomain;
struct Il2CppAssembly;
struct Il2CppImage;
struct Il2CppClass;
struct FieldInfo;
struct Il2CppType;
struct Il2CppThread;
struct Il2CppException;
struct Il2CppString;

struct Il2CppObject {
    Il2CppClass* klass;
    void* monitor;
};

struct Il2CppArray {
    Il2CppObject obj;
    void* bounds;
    uintptr_t max_length;
    // Elements start at offset 0x20
};

// In IL2CPP (including v29..v39), MethodInfo's first member is always methodPointer.
struct MethodInfo {
    void* methodPointer;
};

class Il2CppApi {
public:
    using fn_domain_get = Il2CppDomain* (*)();
    using fn_domain_get_assemblies = const Il2CppAssembly** (*)(const Il2CppDomain*, size_t*);
    using fn_domain_assembly_open = const Il2CppAssembly* (*)(Il2CppDomain*, const char*);
    using fn_assembly_get_image = const Il2CppImage* (*)(const Il2CppAssembly*);
    using fn_image_get_name = const char* (*)(const Il2CppImage*);
    using fn_class_from_name = Il2CppClass* (*)(const Il2CppImage*, const char*, const char*);
    using fn_class_get_name = const char* (*)(Il2CppClass*);
    using fn_class_get_namespace = const char* (*)(Il2CppClass*);
    using fn_class_get_method_from_name = const MethodInfo* (*)(Il2CppClass*, const char*, int);
    using fn_class_get_methods = const MethodInfo* (*)(Il2CppClass*, void**);
    using fn_method_get_name = const char* (*)(const MethodInfo*);
    using fn_method_get_param_count = uint32_t (*)(const MethodInfo*);
    using fn_method_get_param = const Il2CppType* (*)(const MethodInfo*, uint32_t);
    using fn_method_is_generic = bool (*)(const MethodInfo*);
    using fn_class_from_il2cpp_type = Il2CppClass* (*)(const Il2CppType*);
    using fn_class_is_subclass_of = bool (*)(Il2CppClass*, Il2CppClass*, bool);
    using fn_class_get_field_from_name = FieldInfo* (*)(Il2CppClass*, const char*);
    using fn_field_get_offset = size_t (*)(FieldInfo*);
    using fn_field_static_get_value = void (*)(FieldInfo*, void*);
    using fn_class_get_static_field_data = void* (*)(Il2CppClass*);
    using fn_class_get_parent = Il2CppClass* (*)(Il2CppClass*);
    using fn_class_get_element_class = Il2CppClass* (*)(Il2CppClass*);
    using fn_class_array_element_size = int32_t (*)(const Il2CppClass*);
    using fn_array_element_size = int32_t (*)(const Il2CppClass*);
    using fn_array_new = Il2CppArray* (*)(Il2CppClass*, uintptr_t);
    using fn_array_length = uint32_t (*)(Il2CppArray*);
    using fn_object_get_class = Il2CppClass* (*)(Il2CppObject*);
    using fn_object_new = Il2CppObject* (*)(const Il2CppClass*);
    using fn_object_unbox = void* (*)(Il2CppObject*);
    using fn_string_chars = const wchar_t* (*)(Il2CppString*);
    using fn_string_length = int32_t (*)(Il2CppString*);
    using fn_thread_attach = Il2CppThread* (*)(Il2CppDomain*);
    using fn_thread_detach = void (*)(Il2CppThread*);
    using fn_runtime_invoke = Il2CppObject* (*)(const MethodInfo*, void*, void**, Il2CppException**);

    HMODULE gameAssembly = nullptr;
    uintptr_t gaBase = 0;
    size_t gaSize = 0;

    fn_domain_get domain_get = nullptr;
    fn_domain_get_assemblies domain_get_assemblies = nullptr;
    fn_domain_assembly_open domain_assembly_open = nullptr;
    fn_assembly_get_image assembly_get_image = nullptr;
    fn_image_get_name image_get_name = nullptr;
    fn_class_from_name class_from_name = nullptr;
    fn_class_get_name class_get_name = nullptr;
    fn_class_get_namespace class_get_namespace = nullptr;
    fn_class_get_method_from_name class_get_method_from_name = nullptr;
    fn_class_get_methods class_get_methods = nullptr;
    fn_method_get_name method_get_name = nullptr;
    fn_method_get_param_count method_get_param_count = nullptr;
    fn_method_get_param method_get_param = nullptr;
    fn_method_is_generic method_is_generic = nullptr;
    fn_class_from_il2cpp_type class_from_il2cpp_type = nullptr;
    fn_class_is_subclass_of class_is_subclass_of = nullptr;
    fn_class_get_field_from_name class_get_field_from_name = nullptr;
    fn_field_get_offset field_get_offset = nullptr;
    fn_field_static_get_value field_static_get_value = nullptr;
    fn_class_get_static_field_data class_get_static_field_data = nullptr;
    fn_class_get_parent class_get_parent = nullptr;
    fn_class_get_element_class class_get_element_class = nullptr;
    fn_class_array_element_size class_array_element_size = nullptr;
    fn_array_element_size array_element_size = nullptr;
    fn_array_new array_new = nullptr;
    fn_array_length array_length = nullptr;
    fn_object_get_class object_get_class = nullptr;
    fn_object_new object_new = nullptr;
    fn_object_unbox object_unbox = nullptr;
    fn_string_chars string_chars = nullptr;
    fn_string_length string_length = nullptr;
    fn_thread_attach thread_attach = nullptr;
    fn_thread_detach thread_detach = nullptr;
    fn_runtime_invoke runtime_invoke = nullptr;

    static Il2CppApi& Instance() {
        static Il2CppApi inst;
        return inst;
    }

    bool Init() {
        gameAssembly = GetModuleHandleW(L"GameAssembly.dll");
        if (!gameAssembly) {
            KM_LOG_ERROR("GameAssembly.dll is not loaded in process");
            return false;
        }
        gaBase = (uintptr_t)gameAssembly;
        auto* dos = (IMAGE_DOS_HEADER*)gaBase;
        if (dos->e_magic == IMAGE_DOS_SIGNATURE) {
            auto* nt = (IMAGE_NT_HEADERS64*)(gaBase + dos->e_lfanew);
            if (nt->Signature == IMAGE_NT_SIGNATURE) {
                gaSize = nt->OptionalHeader.SizeOfImage;
            }
        }
        KM_LOG_INFO("GameAssembly.dll base=0x%llX size=0x%llX",
            (unsigned long long)gaBase, (unsigned long long)gaSize);

        auto load = [&](auto& fn, const char* name, bool required = true) -> bool {
            fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(GetProcAddress(gameAssembly, name));
            if (!fn && required) {
                KM_LOG_ERROR("Missing required IL2CPP export: %s", name);
                return false;
            }
            return true;
        };

        bool ok = true;
        ok &= load(domain_get, "il2cpp_domain_get");
        ok &= load(domain_get_assemblies, "il2cpp_domain_get_assemblies");
        ok &= load(domain_assembly_open, "il2cpp_domain_assembly_open", false);
        ok &= load(assembly_get_image, "il2cpp_assembly_get_image");
        ok &= load(image_get_name, "il2cpp_image_get_name");
        ok &= load(class_from_name, "il2cpp_class_from_name");
        ok &= load(class_get_name, "il2cpp_class_get_name");
        ok &= load(class_get_namespace, "il2cpp_class_get_namespace");
        ok &= load(class_get_method_from_name, "il2cpp_class_get_method_from_name");
        ok &= load(class_get_methods, "il2cpp_class_get_methods", false);
        ok &= load(method_get_name, "il2cpp_method_get_name", false);
        ok &= load(method_get_param_count, "il2cpp_method_get_param_count", false);
        ok &= load(method_get_param, "il2cpp_method_get_param", false);
        ok &= load(method_is_generic, "il2cpp_method_is_generic", false);
        ok &= load(class_from_il2cpp_type, "il2cpp_class_from_il2cpp_type", false);
        ok &= load(class_is_subclass_of, "il2cpp_class_is_subclass_of", false);
        ok &= load(class_get_field_from_name, "il2cpp_class_get_field_from_name");
        ok &= load(field_get_offset, "il2cpp_field_get_offset");
        ok &= load(field_static_get_value, "il2cpp_field_static_get_value");
        ok &= load(class_get_static_field_data, "il2cpp_class_get_static_field_data", false);
        ok &= load(class_get_parent, "il2cpp_class_get_parent", false);
        ok &= load(class_get_element_class, "il2cpp_class_get_element_class", false);
        ok &= load(class_array_element_size, "il2cpp_class_array_element_size", false);
        ok &= load(array_element_size, "il2cpp_array_element_size", false);
        ok &= load(array_new, "il2cpp_array_new");
        ok &= load(array_length, "il2cpp_array_length");
        ok &= load(object_get_class, "il2cpp_object_get_class");
        ok &= load(object_new, "il2cpp_object_new");
        ok &= load(object_unbox, "il2cpp_object_unbox", false);
        ok &= load(string_chars, "il2cpp_string_chars");
        ok &= load(string_length, "il2cpp_string_length");
        ok &= load(thread_attach, "il2cpp_thread_attach");
        ok &= load(thread_detach, "il2cpp_thread_detach");
        ok &= load(runtime_invoke, "il2cpp_runtime_invoke");
        return ok;
    }

    bool IsInGameAssembly(void* ptr) const {
        uintptr_t p = (uintptr_t)ptr;
        return p >= gaBase && p < gaBase + gaSize;
    }

    const Il2CppImage* FindImage(const char* imageName) const {
        Il2CppDomain* dom = domain_get();
        if (!dom) return nullptr;
        size_t count = 0;
        const Il2CppAssembly** asms = domain_get_assemblies(dom, &count);
        if (!asms) return nullptr;
        for (size_t i = 0; i < count; ++i) {
            const Il2CppImage* img = assembly_get_image(asms[i]);
            if (!img) continue;
            const char* n = image_get_name(img);
            if (n && _stricmp(n, imageName) == 0) {
                return img;
            }
        }
        return nullptr;
    }

    Il2CppClass* FindClass(const Il2CppImage* img, const char* ns, const char* name) const {
        if (!img) return nullptr;
        return class_from_name(img, ns ? ns : "", name);
    }

    // Walks parent classes if field isn't declared directly on klass
    FieldInfo* FindFieldRecursive(Il2CppClass* klass, const char* fieldName) const {
        Il2CppClass* cur = klass;
        while (cur) {
            FieldInfo* f = class_get_field_from_name(cur, fieldName);
            if (f) return f;
            cur = class_get_parent ? class_get_parent(cur) : nullptr;
        }
        return nullptr;
    }

    size_t GetFieldOffset(Il2CppClass* klass, const char* fieldName) const {
        FieldInfo* f = FindFieldRecursive(klass, fieldName);
        if (!f) return (size_t)-1;
        return field_get_offset(f);
    }

    void* GetMethodPtr(Il2CppClass* klass, const char* name, int paramCount, const MethodInfo** outInfo = nullptr) const {
        if (!klass) return nullptr;
        const MethodInfo* mi = class_get_method_from_name(klass, name, paramCount);
        if (!mi) return nullptr;
        if (outInfo) *outInfo = mi;
        void* p = mi->methodPointer;
        if (!IsInGameAssembly(p)) {
            KM_LOG_WARN("Method %s.%s/%d methodPointer=0x%llX outside GameAssembly.dll!",
                class_get_name(klass), name, paramCount, (unsigned long long)(uintptr_t)p);
            return nullptr;
        }
        return p;
    }

    std::string ReadIl2CppString(Il2CppString* s) const {
        if (!s) return {};
        int32_t len = string_length(s);
        if (len <= 0 || len > 4096) return {};
        const wchar_t* ch = string_chars(s);
        if (!ch) return {};
        return WideToUtf8(std::wstring(ch, (size_t)len));
    }

    static bool IsValidPtr(const void* p) {
        uintptr_t v = (uintptr_t)p;
        return v >= 0x10000ULL && v < 0x00007FFFFFFFFFFFULL && ((v & 7) == 0);
    }
};

} // namespace km
