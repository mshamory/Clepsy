#pragma once

#include <string_view>

namespace clepsy::ui {

// INotifyPropertyChanged plumbing shared by the view models (CRTP).
template <typename D>
struct Observable {
    winrt::event_token PropertyChanged(winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler) {
        return changed_.add(handler);
    }
    void PropertyChanged(winrt::event_token const& token) noexcept { changed_.remove(token); }

protected:
    void Raise(std::wstring_view name) {
        if (!changed_) return; // nothing bound yet (e.g. during construction)
        changed_(*static_cast<D*>(this),
                 winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventArgs{winrt::hstring{name}});
    }

    // Assigns and raises only when the value actually changes, so bindings
    // aren't refreshed on every 40 ms tick.
    template <typename T, typename U>
    bool Set(T& field, U&& value, std::wstring_view name) {
        if (field == value) return false;
        field = std::forward<U>(value);
        Raise(name);
        return true;
    }

private:
    winrt::event<winrt::Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> changed_;
};

} // namespace clepsy::ui
