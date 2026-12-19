#include "pch.h"
#include "ArcRing.h"
#if __has_include("ArcRing.g.cpp")
#include "ArcRing.g.cpp"
#endif

#include <cmath>
#include <numbers>

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Media;
using winrt::Windows::Foundation::Point;
using winrt::Windows::Foundation::Size;

namespace winrt::Clepsy::implementation {

namespace {

void OnGeometryChanged(DependencyObject const& d, DependencyPropertyChangedEventArgs const&) {
    get_self<ArcRing>(d.as<Clepsy::ArcRing>())->Redraw();
}

ArcSegment Arc(Point to, double radius, bool large) {
    ArcSegment s;
    s.Point(to);
    s.Size(Size{static_cast<float>(radius), static_cast<float>(radius)});
    s.IsLargeArc(large);
    s.SweepDirection(SweepDirection::Clockwise);
    return s;
}

} // namespace

DependencyProperty ArcRing::s_value{nullptr};
DependencyProperty ArcRing::s_thickness{nullptr};
DependencyProperty ArcRing::s_ringBrush{nullptr};
DependencyProperty ArcRing::s_trackBrush{nullptr};

// Registered on first use: static initializers run before the XAML runtime is up.
void ArcRing::EnsureProperties() {
    if (s_value) return;
    s_value = DependencyProperty::Register(L"Value", xaml_typename<double>(), xaml_typename<Clepsy::ArcRing>(),
                                           PropertyMetadata{box_value(0.0), &OnGeometryChanged});
    s_thickness = DependencyProperty::Register(L"Thickness", xaml_typename<double>(), xaml_typename<Clepsy::ArcRing>(),
                                               PropertyMetadata{box_value(6.0), &OnGeometryChanged});
    s_ringBrush = DependencyProperty::Register(
        L"RingBrush", xaml_typename<Brush>(), xaml_typename<Clepsy::ArcRing>(),
        PropertyMetadata{nullptr, [](DependencyObject const& d, DependencyPropertyChangedEventArgs const& e) {
                             get_self<ArcRing>(d.as<Clepsy::ArcRing>())->arc_.Stroke(e.NewValue().try_as<Brush>());
                         }});
    s_trackBrush = DependencyProperty::Register(
        L"TrackBrush", xaml_typename<Brush>(), xaml_typename<Clepsy::ArcRing>(),
        PropertyMetadata{nullptr, [](DependencyObject const& d, DependencyPropertyChangedEventArgs const& e) {
                             get_self<ArcRing>(d.as<Clepsy::ArcRing>())->track_.Stroke(e.NewValue().try_as<Brush>());
                         }});
}

ArcRing::ArcRing() {
    EnsureProperties();
    IsHitTestVisible(false);
    arc_.StrokeStartLineCap(PenLineCap::Round);
    arc_.StrokeEndLineCap(PenLineCap::Round);
    Children().Append(track_);
    Children().Append(arc_);
    SizeChanged([this](auto&&, auto&&) { Redraw(); });
}

void ArcRing::Redraw() {
    const double thickness = Thickness();
    track_.StrokeThickness(thickness);
    track_.Margin(ThicknessHelper::FromUniformLength(thickness / 2));
    arc_.StrokeThickness(thickness);

    const double width = ActualWidth(), height = ActualHeight();
    const double size = std::min(width, height);
    const double value = std::clamp(Value(), 0.0, 1.0);
    if (size <= thickness || value <= 0) {
        arc_.Data(nullptr);
        return;
    }

    const double radius = (size - thickness) / 2;
    const double cx = width / 2, cy = height / 2;
    PathFigure figure;
    figure.StartPoint(Point{static_cast<float>(cx), static_cast<float>(cy - radius)});
    figure.IsClosed(false);
    figure.IsFilled(false);

    if (value >= 0.9999) {
        // A single arc can't close on itself, so a full ring is drawn as two halves.
        figure.Segments().Append(Arc(Point{static_cast<float>(cx), static_cast<float>(cy + radius)}, radius, false));
        figure.Segments().Append(Arc(Point{static_cast<float>(cx - 0.01), static_cast<float>(cy - radius)}, radius, false));
    } else {
        const double angle = value * 2 * std::numbers::pi;
        const Point end{static_cast<float>(cx + radius * std::sin(angle)), static_cast<float>(cy - radius * std::cos(angle))};
        figure.Segments().Append(Arc(end, radius, value > 0.5));
    }

    PathGeometry geometry;
    geometry.Figures().Append(figure);
    arc_.Data(geometry);
}

} // namespace winrt::Clepsy::implementation
