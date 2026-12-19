#include "pch.h"
#include "Dialogs.h"

#include "Services/Fmt.h"
#include "Services/Sounds.h"
#include "ViewModels/AppState.h"

using namespace winrt;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace std::chrono;

namespace clepsy::dialogs {

namespace {

weak_ref<FrameworkElement> g_host;
bool g_open = false; // only one ContentDialog may be open per XamlRoot
constexpr int kSnoozeChoices[] = {5, 10, 15, 30};

Style Resource(wchar_t const* key) { return Application::Current().Resources().Lookup(box_value(key)).as<Style>(); }

std::wstring Trim(hstring const& text) {
    std::wstring s{text};
    const auto first = s.find_first_not_of(L" \t\r\n");
    if (first == std::wstring::npos) return {};
    return s.substr(first, s.find_last_not_of(L" \t\r\n") - first + 1);
}

NumberBox Number(wchar_t const* header, int value, int max) {
    NumberBox box;
    box.Header(box_value(header));
    box.Minimum(0);
    box.Maximum(max);
    box.Value(value);
    box.SpinButtonPlacementMode(NumberBoxSpinButtonPlacementMode::Compact);
    return box;
}

int Value(NumberBox const& box) {
    const double v = box.Value();
    return std::isnan(v) ? 0 : static_cast<int>(std::clamp(v, box.Minimum(), box.Maximum()));
}

TextBox NameBox(std::wstring const& text, wchar_t const* placeholder = nullptr) {
    TextBox box;
    box.Header(box_value(L"Name"));
    box.Text(text);
    if (placeholder) box.PlaceholderText(placeholder);
    return box;
}

ComboBox Choices(wchar_t const* header, std::vector<std::wstring> const& items, int selected) {
    ComboBox combo;
    combo.Header(box_value(header));
    combo.HorizontalAlignment(HorizontalAlignment::Stretch);
    for (auto const& item : items) combo.Items().Append(box_value(item));
    combo.SelectedIndex(std::max(0, selected));
    return combo;
}

Windows::Foundation::IAsyncOperation<bool> Show(hstring title, UIElement content, hstring primary) {
    auto root = g_host.get();
    if (!root || !root.XamlRoot() || g_open) co_return false;
    ContentDialog dialog;
    dialog.XamlRoot(root.XamlRoot());
    dialog.Style(Resource(L"DefaultContentDialogStyle"));
    dialog.RequestedTheme(root.ActualTheme());
    dialog.Title(box_value(title));
    dialog.Content(content);
    dialog.PrimaryButtonText(primary);
    dialog.CloseButtonText(L"Cancel");
    dialog.DefaultButton(ContentDialogButton::Primary);
    g_open = true;
    const auto result = co_await dialog.ShowAsync();
    g_open = false;
    co_return result == ContentDialogResult::Primary;
}

fire_and_forget TimerDialog(Clepsy::TimerVm timer) {
    auto& state = ui::State();
    Duration duration = 5min;
    if (timer) {
        if (auto* t = state.Engine().find(get_self<Clepsy::implementation::TimerVm>(timer)->Id())) duration = t->duration;
    }
    const auto total = duration_cast<seconds>(duration).count();
    auto name = NameBox(timer ? std::wstring{timer.Name()} : std::format(L"Timer {}", state.Timers().Size() + 1));
    auto hours = Number(L"Hours", static_cast<int>(total / 3600), 99);
    auto minutes = Number(L"Minutes", static_cast<int>(total / 60 % 60), 59);
    auto secs = Number(L"Seconds", static_cast<int>(total % 60), 59);

    Grid fields;
    fields.ColumnSpacing(8);
    int column = 0;
    for (auto const& box : {hours, minutes, secs}) {
        fields.ColumnDefinitions().Append(ColumnDefinition{});
        Grid::SetColumn(box, column++);
        fields.Children().Append(box);
    }
    StackPanel content;
    content.Spacing(16);
    content.Width(320);
    content.Children().Append(name);
    content.Children().Append(fields);

    if (!co_await Show(timer ? L"Edit timer" : L"Add timer", content, timer ? L"Save" : L"Start")) co_return;
    const auto length = std::chrono::hours{Value(hours)} + std::chrono::minutes{Value(minutes)} + seconds{Value(secs)};
    if (length <= Duration::zero()) co_return;
    std::wstring label = Trim(name.Text());
    if (label.empty()) label = L"Timer";
    if (!timer) state.CreateTimer(label, length, true);
    else get_self<Clepsy::implementation::TimerVm>(timer)->Update(label, length);
}

fire_and_forget AlarmDialog(Clepsy::AlarmVm alarm) {
    auto& state = ui::State();
    auto* impl = alarm ? get_self<Clepsy::implementation::AlarmVm>(alarm) : nullptr;

    TimePicker picker;
    picker.Header(box_value(L"Time"));
    picker.ClockIdentifier(fmt::Uses24Hour() ? L"24HourClock" : L"12HourClock");
    picker.Time(impl ? Windows::Foundation::TimeSpan{std::chrono::hours{impl->Hour()} + std::chrono::minutes{impl->Minute()}}
                     : Windows::Foundation::TimeSpan{7h});
    picker.HorizontalAlignment(HorizontalAlignment::Stretch);

    auto label = NameBox(impl ? std::wstring{alarm.Label()} : L"", L"Alarm");
    const int days = impl ? impl->Days() : 0b0011111;
    static constexpr wchar_t const* letters[] = {L"M", L"T", L"W", L"T", L"F", L"S", L"S"};
    static constexpr wchar_t const* names[] = {L"Monday", L"Tuesday", L"Wednesday", L"Thursday", L"Friday", L"Saturday", L"Sunday"};
    StackPanel dayToggles;
    dayToggles.Orientation(Orientation::Horizontal);
    dayToggles.Spacing(6);
    std::vector<Primitives::ToggleButton> toggles;
    for (int i = 0; i < 7; ++i) {
        Primitives::ToggleButton chip;
        chip.Content(box_value(letters[i]));
        chip.IsChecked((days & (1 << i)) != 0);
        chip.Style(Resource(L"DayChipStyle"));
        Automation::AutomationProperties::SetName(chip, names[i]);
        toggles.push_back(chip);
        dayToggles.Children().Append(chip);
    }
    StackPanel repeat;
    repeat.Spacing(8);
    TextBlock repeatLabel;
    repeatLabel.Text(L"Repeats (none selected rings once)");
    repeatLabel.Style(Resource(L"BodyTextBlockStyle"));
    repeat.Children().Append(repeatLabel);
    repeat.Children().Append(dayToggles);

    std::vector<std::wstring> soundNames;
    for (auto const& s : sounds::All()) soundNames.push_back(s.name);
    auto sound = Choices(L"Sound", soundNames,
                         sounds::IndexOf(impl ? impl->Sound() : std::wstring{state.Settings().DefaultSound()}));
    std::vector<std::wstring> snoozeNames;
    for (int m : kSnoozeChoices) snoozeNames.push_back(std::format(L"{} minutes", m));
    const int snoozeNow = impl ? impl->SnoozeMinutes() : state.Settings().DefaultSnoozeMinutes();
    const auto snoozeAt = std::ranges::find(kSnoozeChoices, snoozeNow) - std::begin(kSnoozeChoices);
    auto snooze = Choices(L"Snooze", snoozeNames, snoozeAt < 4 ? static_cast<int>(snoozeAt) : 1);

    StackPanel content;
    content.Spacing(16);
    content.Width(320);
    for (UIElement e : std::initializer_list<UIElement>{picker, label, repeat, sound, snooze}) content.Children().Append(e);

    if (!co_await Show(alarm ? L"Edit alarm" : L"Add alarm", content, L"Save")) co_return;
    int mask = 0;
    for (int i = 0; i < 7; ++i)
        if (auto checked = toggles[i].IsChecked(); checked && checked.Value()) mask |= 1 << i;
    const std::wstring soundKey = sounds::All()[std::max(0, sound.SelectedIndex())].key;
    const int snoozeMinutes = kSnoozeChoices[std::max(0, snooze.SelectedIndex())];
    const auto selected = picker.SelectedTime();
    const auto time = duration_cast<minutes>(selected ? selected.Value() : picker.Time()).count();
    const int hour = static_cast<int>(time / 60), minute = static_cast<int>(time % 60);
    if (!alarm) state.CreateAlarm(Trim(label.Text()), hour, minute, mask, soundKey, snoozeMinutes);
    else impl->Update(Trim(label.Text()), hour, minute, mask, soundKey, snoozeMinutes);
}

} // namespace

void SetHost(FrameworkElement const& root) { g_host = make_weak(root); }

fire_and_forget AddTimer() { TimerDialog(nullptr); co_return; }
fire_and_forget EditTimer(Clepsy::TimerVm timer) { TimerDialog(timer); co_return; }
fire_and_forget AddAlarm() { AlarmDialog(nullptr); co_return; }
fire_and_forget EditAlarm(Clepsy::AlarmVm alarm) { AlarmDialog(alarm); co_return; }

fire_and_forget AddStopwatch(std::function<void()> then) {
    auto& state = ui::State();
    auto name = NameBox(std::format(L"Stopwatch {}", state.Stopwatches().Size() + 1));
    if (!co_await Show(L"Add stopwatch", name, L"Add")) co_return;
    const auto text = Trim(name.Text());
    if (text.empty()) co_return;
    state.CreateStopwatch(text);
    if (then) then();
}

fire_and_forget RenameStopwatch(Clepsy::StopwatchVm stopwatch) {
    auto name = NameBox(std::wstring{stopwatch.Name()});
    if (!co_await Show(L"Rename stopwatch", name, L"Save")) co_return;
    const auto text = Trim(name.Text());
    if (!text.empty()) get_self<Clepsy::implementation::StopwatchVm>(stopwatch)->Rename(text);
}

} // namespace clepsy::dialogs
