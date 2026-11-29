#include "audio.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

#include "game.h"

namespace blockfall {
namespace {

constexpr int kSampleRate = 48000;
constexpr int kSamplesPerMillisecond = kSampleRate / 1000;
constexpr int kQueueLimitBytes = 100 * kSamplesPerMillisecond * sizeof(float);

struct Note {
  float start_hz;
  float end_hz;
  int duration_ms;
  float gain;
};

constexpr std::array kRotate = {Note{580, 800, 48, 0.11f}};
constexpr std::array kLand = {Note{205, 90, 80, 0.17f}};
constexpr std::array kClear = {Note{523, 523, 65, 0.17f},
                               Note{659, 659, 65, 0.17f},
                               Note{784, 1047, 145, 0.18f}};
constexpr std::array kGameOver = {Note{440, 440, 110, 0.15f},
                                  Note{349, 349, 110, 0.15f},
                                  Note{262, 196, 220, 0.16f}};

std::span<const Note> NotesFor(Game::Sound sound) {
  switch (sound) {
    case Game::Sound::kRotate:
      return kRotate;
    case Game::Sound::kLand:
      return kLand;
    case Game::Sound::kClear:
      return kClear;
    case Game::Sound::kGameOver:
      return kGameOver;
    case Game::Sound::kNone:
      return {};
  }
  return {};
}

void AppendNote(const Note& note, std::vector<float>& samples) {
  const int count = note.duration_ms * kSamplesPerMillisecond;
  constexpr float kRadiansPerSample =
      2.0f * std::numbers::pi_v<float> / kSampleRate;
  float phase = 0.0f;
  for (int i = 0; i < count; ++i) {
    const float progress = static_cast<float>(i) / (count - 1);
    const float attack = std::min(1.0f, i / (4.0f * kSamplesPerMillisecond));
    const float decay = 1.0f - progress;
    const float frequency = std::lerp(note.start_hz, note.end_hz, progress);
    phase += frequency * kRadiansPerSample;
    const float tone = std::sin(phase) + 0.18f * std::sin(2.0f * phase);
    samples.push_back(tone * note.gain * attack * decay * decay);
  }
}

}  // namespace

bool Audio::Initialize() {
  if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
    return false;
  }
  const SDL_AudioSpec spec{SDL_AUDIO_F32, 1, kSampleRate};
  decltype(stream_) stream(
      SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec,
                                nullptr, nullptr),
      SDL_DestroyAudioStream);
  if (!stream || !SDL_ResumeAudioStreamDevice(stream.get())) {
    return false;
  }
  stream_ = std::move(stream);
  return true;
}

void Audio::Play(Game::Sound sound) const {
  if (!stream_ || sound == Game::Sound::kNone) {
    return;
  }
  if (sound == Game::Sound::kClear || sound == Game::Sound::kGameOver) {
    Stop();
  } else if (SDL_GetAudioStreamQueued(stream_.get()) > kQueueLimitBytes) {
    return;
  }

  std::vector<float> samples;
  for (const Note& note : NotesFor(sound)) {
    AppendNote(note, samples);
  }
  if (!SDL_PutAudioStreamData(
          stream_.get(), samples.data(),
          static_cast<int>(samples.size() * sizeof(float)))) {
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Sound playback failed: %s",
                SDL_GetError());
  }
}

void Audio::Stop() const {
  if (stream_) {
    SDL_ClearAudioStream(stream_.get());
  }
}

}  // namespace blockfall
