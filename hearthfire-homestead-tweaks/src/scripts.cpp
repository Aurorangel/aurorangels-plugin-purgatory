#include "pch.h"

#include "scripts.h"

namespace hht::scripts
{
    object_ptr find(RE::TESObjectREFR* a_ref, std::string_view a_script)
    {
        object_ptr result;
        auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
        if (!vm || !a_ref) {
            return result;
        }
        auto* policy = vm->GetObjectHandlePolicy();
        if (!policy) {
            return result;
        }
        const auto handle = policy->GetHandleForObject(static_cast<RE::VMTypeID>(a_ref->GetFormType()), a_ref);
        if (handle == policy->EmptyHandle()) {
            return result;
        }
        const std::string name{ a_script };
        vm->FindBoundObject(handle, name.c_str(), result);
        return result;
    }

    bool call(RE::TESObjectREFR* a_ref, std::string_view a_script, std::string_view a_function)
    {
        auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
        auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
        if (!policy || !a_ref) {
            return false;
        }
        const auto handle = policy->GetHandleForObject(static_cast<RE::VMTypeID>(a_ref->GetFormType()), a_ref);
        if (handle == policy->EmptyHandle()) {
            return false;
        }
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
        auto* args = RE::MakeFunctionArguments();  // no arguments. the vm frees it.
        return vm->DispatchMethodCall2(handle, RE::BSFixedString(a_script), RE::BSFixedString(a_function), args, callback);
    }

    bool set_float(const object_ptr& a_object, std::string_view a_property, float a_value)
    {
        if (!a_object) {
            return false;
        }
        auto* variable = a_object->GetProperty(RE::BSFixedString(a_property));
        if (!variable) {
            return false;
        }
        variable->SetFloat(a_value);
        return true;
    }

    void for_each_loaded_ref(const std::function<void(RE::TESObjectREFR*)>& a_func)
    {
        auto* tes = RE::TES::GetSingleton();
        if (!tes) {
            return;
        }
        tes->ForEachReference([&](RE::TESObjectREFR* a_ref) {
            if (a_ref) {
                a_func(a_ref);
            }
            return RE::BSContainer::ForEachResult::kContinue;
        });
    }
}
