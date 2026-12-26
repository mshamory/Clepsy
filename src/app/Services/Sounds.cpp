#include "pch.h"
#include "Sounds.h"

#include "core/Wave.h"

#include <mmsystem.h>
#include <xaudio2.h>

#include <fstream>
#include <iterator>
#include <memory>

namespace clepsy::sounds {

const std::vector<Sound>& All() {
    static const std::vector<Sound> all = [] {
        std::vector<Sound> v;
        v.push_back({L"Alarm", L"Alarm 1"});
        for (int i = 2; i <= 10; ++i) v.push_back({std::format(L"Alarm{}", i), std::format(L"Alarm {}", i)});
        return v;
    }();
    return all;
}

int IndexOf(std::wstring_view key) {
    const auto& all = All();
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i].key == key) return static_cast<int>(i);
    return -1;
}

std::wstring Name(std::wstring_view key) {
    const int i = IndexOf(key);
    return i >= 0 ? All()[i].name : All()[0].name;
}

std::wstring EventUri(std::wstring_view key) {
    return L"ms-winsoundevent:Notification.Looping." + All()[std::max(0, IndexOf(key))].key;
}

namespace {

constexpr Duration kFadeIn = std::chrono::seconds{30};
constexpr double kFadeFrom = 0.1;

// Alarm01.wav ... Alarm10.wav ship with Windows.
std::wstring FilePath(int index) {
    wchar_t windir[MAX_PATH]{};
    GetWindowsDirectoryW(windir, MAX_PATH);
    return std::format(L"{}\\Media\\Alarm{:02}.wav", windir, index + 1);
}

// One sound looping on the default audio device (XAudio2 follows it when the user
// switches devices). The fade-in is computed up front as a first buffer that runs
// into the endless loop, so nothing has to wake up to turn the volume.
class Player final : IXAudio2EngineCallback {
public:
    // `failed` is called on an audio thread if the audio device breaks down.
    explicit Player(std::function<void()> failed) : failed_(std::move(failed)) {}
    Player(Player const&) = delete;
    Player& operator=(Player const&) = delete;
    ~Player() {
        if (source_) source_->DestroyVoice();
        if (master_) master_->DestroyVoice();
        if (engine_) engine_->UnregisterForCallbacks(this);
    }

    bool Start(std::wstring const& path, bool gentle) {
        std::ifstream in(path, std::ios::binary);
        if (!in) return false;
        const std::vector<char> bytes{std::istreambuf_iterator<char>{in}, {}};
        auto wave = parse_wave({reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()});
        if (!wave) return false;
        loop_ = std::move(wave->samples);

        WAVEFORMATEX format{};
        format.wFormatTag = WAVE_FORMAT_PCM;
        format.nChannels = wave->channels;
        format.nSamplesPerSec = wave->sampleRate;
        format.wBitsPerSample = 16;
        format.nBlockAlign = static_cast<WORD>(format.nChannels * 2);
        format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;

        if (FAILED(XAudio2Create(engine_.put()))) return false;
        engine_->RegisterForCallbacks(this);
        if (FAILED(engine_->CreateMasteringVoice(&master_, XAUDIO2_DEFAULT_CHANNELS, XAUDIO2_DEFAULT_SAMPLERATE, 0, nullptr,
                                                 nullptr, AudioCategory_Alerts)) ||
            FAILED(engine_->CreateSourceVoice(&source_, &format)))
            return false;

        if (gentle) {
            wave->samples = std::move(loop_);
            intro_ = fade_in(*wave, kFadeIn, kFadeFrom);
            loop_ = std::move(wave->samples);
        }
        if (!intro_.empty() && !Submit(intro_, 0)) return false;
        return Submit(loop_, XAUDIO2_LOOP_INFINITE) && SUCCEEDED(source_->Start());
    }

private:
    bool Submit(std::vector<std::int16_t> const& samples, UINT32 loops) {
        XAUDIO2_BUFFER buffer{};
        buffer.AudioBytes = static_cast<UINT32>(samples.size() * sizeof(samples[0]));
        buffer.pAudioData = reinterpret_cast<const BYTE*>(samples.data());
        buffer.LoopCount = loops;
        return SUCCEEDED(source_->SubmitSourceBuffer(&buffer));
    }

    void __stdcall OnProcessingPassStart() noexcept override {}
    void __stdcall OnProcessingPassEnd() noexcept override {}
    void __stdcall OnCriticalError(HRESULT) noexcept override { failed_(); }

    std::function<void()> failed_;
    winrt::com_ptr<IXAudio2> engine_;
    IXAudio2MasteringVoice* master_ = nullptr;
    IXAudio2SourceVoice* source_ = nullptr;
    std::vector<std::int16_t> intro_, loop_; // XAudio2 reads these while playing
};

std::wstring g_playing;           // the sound's key; empty when silent
std::unique_ptr<Player> g_player; // null while silent or using the fallback
unsigned g_session = 0;           // tells a late failure of an earlier sound apart

// Plain playback, without a fade-in, if XAudio2 can't play the sound.
void PlayFallback(std::wstring const& path) {
    if (!PlaySoundW(path.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_LOOP | SND_NODEFAULT))
        MessageBeep(MB_ICONEXCLAMATION);
}

void Begin(int index, bool gentle) {
    const unsigned session = ++g_session;
    // The device is gone (unplugged, driver restarted): start over on whatever is the
    // default now, from the UI thread and at full volume, since it was already ringing.
    auto ui = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
    auto failed = [ui, session, index] {
        if (ui) ui.TryEnqueue([session, index] {
            if (session == g_session && !g_playing.empty()) Begin(index, false);
        });
    };
    g_player.reset();
    auto player = std::make_unique<Player>(failed);
    if (player->Start(FilePath(index), gentle)) g_player = std::move(player);
    else PlayFallback(FilePath(index));
}

} // namespace

void PlayLooping(std::wstring_view key, bool gentle) {
    const int i = std::max(0, IndexOf(key));
    if (g_playing == All()[i].key) return;
    Stop();
    g_playing = All()[i].key;
    Begin(i, gentle);
}

void Stop() {
    if (g_playing.empty()) return;
    ++g_session;
    g_playing.clear();
    if (g_player) g_player.reset();
    else PlaySoundW(nullptr, nullptr, 0);
}

} // namespace clepsy::sounds
