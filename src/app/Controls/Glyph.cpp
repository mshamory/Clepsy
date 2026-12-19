#include "pch.h"
#include "Glyph.h"
#if __has_include("Glyph.g.cpp")
#include "Glyph.g.cpp"
#endif

#include "Icons.h"

using namespace winrt::Microsoft::UI::Xaml;

namespace winrt::Clepsy::implementation {

DependencyProperty Glyph::s_kind{nullptr};

// Registered on first use: static initializers run before the XAML runtime is up.
void Glyph::EnsureProperties() {
    if (s_kind) return;
    s_kind = DependencyProperty::Register(
        L"Kind", xaml_typename<hstring>(), xaml_typename<Clepsy::Glyph>(),
        PropertyMetadata{nullptr, [](DependencyObject const& d, DependencyPropertyChangedEventArgs const&) {
                             get_self<Glyph>(d.as<Clepsy::Glyph>())->UpdateGlyph();
                         }});
}

Glyph::Glyph() {
    EnsureProperties();
    Width(16);
    Height(16);
    IsTabStop(false);

    // A Segoe Fluent Icons glyph at its design size (16), scaled to the control's
    // Width/Height; it is drawn in the control's (inherited) Foreground.
    icon_.FontFamily(clepsy::icons::SymbolFont());
    icon_.FontSize(16);
    Data::Binding binding;
    binding.Source(*this);
    binding.Path(PropertyPath{L"Foreground"});
    icon_.SetBinding(Controls::IconElement::ForegroundProperty(), binding);

    Controls::Viewbox viewbox;
    viewbox.Stretch(Media::Stretch::Uniform);
    viewbox.Child(icon_);
    Content(viewbox);
}

void Glyph::UpdateGlyph() { icon_.Glyph(hstring{clepsy::icons::Glyph(Kind())}); }

} // namespace winrt::Clepsy::implementation
