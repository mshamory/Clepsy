#pragma once

#include "Glyph.g.h"

namespace winrt::Clepsy::implementation {

struct Glyph : GlyphT<Glyph> {
    Glyph();

    hstring Kind() const { return unbox_value_or<hstring>(GetValue(KindProperty()), L""); }
    void Kind(hstring const& v) { SetValue(KindProperty(), box_value(v)); }
    static Microsoft::UI::Xaml::DependencyProperty KindProperty() { EnsureProperties(); return s_kind; }
    static void EnsureProperties();
    void UpdateGlyph();

private:

    static Microsoft::UI::Xaml::DependencyProperty s_kind;
    Microsoft::UI::Xaml::Controls::FontIcon icon_;
};

} // namespace winrt::Clepsy::implementation

namespace winrt::Clepsy::factory_implementation {
struct Glyph : GlyphT<Glyph, implementation::Glyph> {};
} // namespace winrt::Clepsy::factory_implementation
