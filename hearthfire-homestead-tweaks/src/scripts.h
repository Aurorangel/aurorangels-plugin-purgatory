#pragma once

// small helpers to read and change the papyrus scripts the game already attaches to
// objects (the planters and the hatchery keep their vanilla scripts: this mod only
// changes a few of their values, no script file is replaced).

namespace hht::scripts
{
    using object_ptr = RE::BSTSmartPointer<RE::BSScript::Object>;

    // the script instance named a_script on this reference, or empty if it has none.
    object_ptr find(RE::TESObjectREFR* a_ref, std::string_view a_script);

    // sets a float property (for example growDays). returns false if it does not exist.
    bool set_float(const object_ptr& a_object, std::string_view a_property, float a_value);

    // reads a property that holds a form (message, form list...). nullptr if empty.
    template <class T>
    T* get_form(const object_ptr& a_object, std::string_view a_property)
    {
        if (!a_object) {
            return nullptr;
        }
        auto* variable = a_object->GetProperty(RE::BSFixedString(a_property));
        if (!variable || variable->IsNoneObject() || !variable->IsObject()) {
            return nullptr;
        }
        return variable->Unpack<T*>();
    }

    // calls a function of the script, with no arguments (like GrowPlantedItem()).
    // it runs later, in papyrus' own time. returns false if the script is not there.
    bool call(RE::TESObjectREFR* a_ref, std::string_view a_script, std::string_view a_function);

    // runs a_func on every reference in the cells that are loaded right now.
    void for_each_loaded_ref(const std::function<void(RE::TESObjectREFR*)>& a_func);
}
