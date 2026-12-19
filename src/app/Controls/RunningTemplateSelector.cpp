#include "pch.h"
#include "RunningTemplateSelector.h"
#if __has_include("RunningTemplateSelector.g.cpp")
#include "RunningTemplateSelector.g.cpp"
#endif

namespace winrt::Clepsy::implementation {

Microsoft::UI::Xaml::DataTemplate RunningTemplateSelector::SelectTemplateCore(Windows::Foundation::IInspectable const& item) {
    return item.try_as<Clepsy::TimerVm>() ? timer_ : stopwatch_;
}

Microsoft::UI::Xaml::DataTemplate RunningTemplateSelector::SelectTemplateCore(Windows::Foundation::IInspectable const& item,
                                                                             Microsoft::UI::Xaml::DependencyObject const&) {
    return SelectTemplateCore(item);
}

} // namespace winrt::Clepsy::implementation
