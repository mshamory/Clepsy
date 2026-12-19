#pragma once

#include "ArcRing.g.h"

namespace winrt::Clepsy::implementation {

struct ArcRing : ArcRingT<ArcRing> {
    ArcRing();

    double Value() const { return unbox_value<double>(GetValue(ValueProperty())); }
    void Value(double v) { SetValue(ValueProperty(), box_value(v)); }
    double Thickness() const { return unbox_value<double>(GetValue(ThicknessProperty())); }
    void Thickness(double v) { SetValue(ThicknessProperty(), box_value(v)); }
    Microsoft::UI::Xaml::Media::Brush RingBrush() const { return GetValue(RingBrushProperty()).try_as<Microsoft::UI::Xaml::Media::Brush>(); }
    void RingBrush(Microsoft::UI::Xaml::Media::Brush const& v) { SetValue(RingBrushProperty(), v); }
    Microsoft::UI::Xaml::Media::Brush TrackBrush() const { return GetValue(TrackBrushProperty()).try_as<Microsoft::UI::Xaml::Media::Brush>(); }
    void TrackBrush(Microsoft::UI::Xaml::Media::Brush const& v) { SetValue(TrackBrushProperty(), v); }

    static void EnsureProperties();
    static Microsoft::UI::Xaml::DependencyProperty ValueProperty() { EnsureProperties(); return s_value; }
    static Microsoft::UI::Xaml::DependencyProperty ThicknessProperty() { EnsureProperties(); return s_thickness; }
    static Microsoft::UI::Xaml::DependencyProperty RingBrushProperty() { EnsureProperties(); return s_ringBrush; }
    static Microsoft::UI::Xaml::DependencyProperty TrackBrushProperty() { EnsureProperties(); return s_trackBrush; }

    void Redraw();

private:

    static Microsoft::UI::Xaml::DependencyProperty s_value, s_thickness, s_ringBrush, s_trackBrush;
    Microsoft::UI::Xaml::Shapes::Ellipse track_;
    Microsoft::UI::Xaml::Shapes::Path arc_;
};

} // namespace winrt::Clepsy::implementation

namespace winrt::Clepsy::factory_implementation {
struct ArcRing : ArcRingT<ArcRing, implementation::ArcRing> {};
} // namespace winrt::Clepsy::factory_implementation
