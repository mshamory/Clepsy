#pragma once

#include "RunningTemplateSelector.g.h"

namespace winrt::Clepsy::implementation {

struct RunningTemplateSelector : RunningTemplateSelectorT<RunningTemplateSelector> {
    RunningTemplateSelector() = default;

    Microsoft::UI::Xaml::DataTemplate TimerTemplate() const { return timer_; }
    void TimerTemplate(Microsoft::UI::Xaml::DataTemplate const& v) { timer_ = v; }
    Microsoft::UI::Xaml::DataTemplate StopwatchTemplate() const { return stopwatch_; }
    void StopwatchTemplate(Microsoft::UI::Xaml::DataTemplate const& v) { stopwatch_ = v; }

    Microsoft::UI::Xaml::DataTemplate SelectTemplateCore(Windows::Foundation::IInspectable const& item);
    Microsoft::UI::Xaml::DataTemplate SelectTemplateCore(Windows::Foundation::IInspectable const& item,
                                                         Microsoft::UI::Xaml::DependencyObject const&);

private:
    Microsoft::UI::Xaml::DataTemplate timer_{nullptr};
    Microsoft::UI::Xaml::DataTemplate stopwatch_{nullptr};
};

} // namespace winrt::Clepsy::implementation

namespace winrt::Clepsy::factory_implementation {
struct RunningTemplateSelector : RunningTemplateSelectorT<RunningTemplateSelector, implementation::RunningTemplateSelector> {};
} // namespace winrt::Clepsy::factory_implementation
