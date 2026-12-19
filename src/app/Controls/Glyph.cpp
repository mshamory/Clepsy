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
                             get_self<Glyph>(d.as<Clepsy::Glyph>())->UpdateGeometry();
                         }});
}

Glyph::Glyph() {
    EnsureProperties();
    Width(16);
    Height(16);
    IsTabStop(false);
    path_.HorizontalAlignment(HorizontalAlignment::Left);
    path_.VerticalAlignment(VerticalAlignment::Top);

    // Fill follows the control's (inherited) Foreground.
    Data::Binding binding;
    binding.Source(*this);
    binding.Path(PropertyPath{L"Foreground"});
    path_.SetBinding(Shapes::Shape::FillProperty(), binding);

    Controls::Grid box;
    box.Width(20);
    box.Height(20);
    box.Children().Append(path_);
    Controls::Viewbox viewbox;
    viewbox.Stretch(Media::Stretch::Uniform);
    viewbox.Child(box);
    Content(viewbox);
}

void Glyph::UpdateGeometry() { path_.Data(clepsy::icons::Geometry(Kind())); }

} // namespace winrt::Clepsy::implementation
