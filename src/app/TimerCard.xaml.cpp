#include "pch.h"
#include "TimerCard.xaml.h"
#if __has_include("TimerCard.g.cpp")
#include "TimerCard.g.cpp"
#endif

#include "Services/Dialogs.h"
#include "Shell.h"
#include "ViewModels/AppState.h"

using namespace winrt;
using namespace winrt::Microsoft::UI::Xaml;
using winrt::Windows::Foundation::IInspectable;

namespace winrt::Clepsy::implementation {

DependencyProperty TimerCard::TimerProperty() {
    static DependencyProperty property = DependencyProperty::Register(
        L"Timer", xaml_typename<Clepsy::TimerVm>(), xaml_typename<Clepsy::TimerCard>(), PropertyMetadata{nullptr});
    return property;
}

void TimerCard::Toggle_Click(IInspectable const&, RoutedEventArgs const&) {
    if (auto t = Timer()) t.Toggle();
}
void TimerCard::Reset_Click(IInspectable const&, RoutedEventArgs const&) {
    if (auto t = Timer()) t.Reset();
}
void TimerCard::AddMinute_Click(IInspectable const&, RoutedEventArgs const&) {
    if (auto t = Timer()) t.AddMinute();
}
void TimerCard::Overlay_Click(IInspectable const&, RoutedEventArgs const&) {
    if (auto t = Timer()) clepsy::shell::ShowOverlay(t);
}
void TimerCard::Edit_Click(IInspectable const&, RoutedEventArgs const&) {
    if (auto t = Timer()) clepsy::dialogs::EditTimer(t);
}
void TimerCard::Delete_Click(IInspectable const&, RoutedEventArgs const&) {
    if (auto t = Timer()) clepsy::ui::State().DeleteTimer(t);
}

} // namespace winrt::Clepsy::implementation
