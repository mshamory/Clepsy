#include "pch.h"
#include "AlarmRow.xaml.h"
#if __has_include("AlarmRow.g.cpp")
#include "AlarmRow.g.cpp"
#endif

#include "Services/Dialogs.h"
#include "ViewModels/AppState.h"

using namespace winrt;
using namespace winrt::Microsoft::UI::Xaml;
using winrt::Windows::Foundation::IInspectable;

namespace winrt::Clepsy::implementation {

DependencyProperty AlarmRow::AlarmProperty() {
    static DependencyProperty property = DependencyProperty::Register(
        L"Alarm", xaml_typename<Clepsy::AlarmVm>(), xaml_typename<Clepsy::AlarmRow>(), PropertyMetadata{nullptr});
    return property;
}

void AlarmRow::Edit_Click(IInspectable const&, RoutedEventArgs const&) {
    if (auto a = Alarm()) clepsy::dialogs::EditAlarm(a);
}
void AlarmRow::Delete_Click(IInspectable const&, RoutedEventArgs const&) {
    if (auto a = Alarm()) clepsy::ui::State().DeleteAlarm(a);
}

} // namespace winrt::Clepsy::implementation
