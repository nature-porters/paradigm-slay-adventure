#include "audio/AudioManager.h"

#include <algorithm>

#include "cocos2d.h"
#include "audio/include/AudioEngine.h"

namespace ccg {

namespace {
constexpr const char* kMusicEnabledKey = "audio_music_enabled";
constexpr const char* kSfxEnabledKey = "audio_sfx_enabled";
constexpr const char* kMusicVolumeKey = "audio_music_volume";
constexpr const char* kSfxVolumeKey = "audio_sfx_volume";
constexpr float kDefaultMusicVolume = 0.35f;
constexpr float kDefaultSfxVolume = 0.65f;
}  // namespace

AudioManager& AudioManager::Get() {
  static AudioManager instance;
  return instance;
}

AudioManager::AudioManager() {
  auto* defaults = cocos2d::UserDefault::getInstance();
  music_volume_ = defaults->getFloatForKey(kMusicVolumeKey, kDefaultMusicVolume);
  sfx_volume_ = defaults->getFloatForKey(kSfxVolumeKey, kDefaultSfxVolume);
  music_volume_ = std::max(0.0f, std::min(1.0f, music_volume_));
  sfx_volume_ = std::max(0.0f, std::min(1.0f, sfx_volume_));
  music_enabled_ = music_volume_ > 0.0f;
  sfx_enabled_ = sfx_volume_ > 0.0f;
}

void AudioManager::PlayMenuMusic() {
  PlayMusic("audio/bgm/menu.mp3");
}

void AudioManager::PlayBattleMusic() {
  PlayMusic("audio/bgm/battle.mp3");
}

void AudioManager::PlayMusic(const std::string& path) {
  if (!music_enabled_) {
    return;
  }
  auto* files = cocos2d::FileUtils::getInstance();
  if (!files->isFileExist(path)) {
    return;
  }

  using cocos2d::experimental::AudioEngine;
  if (current_music_ == path && music_audio_id_ >= 0 &&
      AudioEngine::getState(music_audio_id_) ==
          AudioEngine::AudioState::PLAYING) {
    return;
  }

  if (music_audio_id_ >= 0) {
    AudioEngine::stop(music_audio_id_);
    music_audio_id_ = -1;
  }
  music_audio_id_ = AudioEngine::play2d(path, true, music_volume_);
  current_music_ = path;
}

void AudioManager::StopMusic() {
  using cocos2d::experimental::AudioEngine;
  if (music_audio_id_ >= 0) {
    AudioEngine::stop(music_audio_id_);
    music_audio_id_ = -1;
  }
  current_music_.clear();
}

void AudioManager::PauseMusic() {
  using cocos2d::experimental::AudioEngine;
  if (music_audio_id_ >= 0) {
    AudioEngine::pause(music_audio_id_);
  }
}

void AudioManager::ResumeMusic() {
  using cocos2d::experimental::AudioEngine;
  if (!music_enabled_ || music_audio_id_ < 0) {
    return;
  }
  AudioEngine::resume(music_audio_id_);
}

void AudioManager::PlaySfx(const std::string& path) {
  if (!sfx_enabled_) {
    return;
  }
  auto* files = cocos2d::FileUtils::getInstance();
  if (!files->isFileExist(path)) {
    return;
  }
  using cocos2d::experimental::AudioEngine;
  AudioEngine::play2d(path, false, sfx_volume_);
}

void AudioManager::PlayCard() {
  PlaySfx("audio/sfx/card.mp3");
}

void AudioManager::PlayHit() {
  PlaySfx("audio/sfx/hit.mp3");
}

void AudioManager::PlayBlock() {
  PlaySfx("audio/sfx/block.mp3");
}

void AudioManager::PlayVictory() {
  PlaySfx("audio/sfx/victory.mp3");
}

void AudioManager::PlayDefeat() {
  PlaySfx("audio/sfx/defeat.mp3");
}

void AudioManager::SetMusicEnabled(bool enabled) {
  music_enabled_ = enabled;
  cocos2d::UserDefault::getInstance()->setBoolForKey(kMusicEnabledKey, enabled);
  if (!enabled) {
    StopMusic();
  }
}

void AudioManager::SetSfxEnabled(bool enabled) {
  sfx_enabled_ = enabled;
  cocos2d::UserDefault::getInstance()->setBoolForKey(kSfxEnabledKey, enabled);
}

void AudioManager::SetMusicVolume(float volume) {
  music_volume_ = std::max(0.0f, std::min(1.0f, volume));
  music_enabled_ = music_volume_ > 0.0f;
  auto* defaults = cocos2d::UserDefault::getInstance();
  defaults->setFloatForKey(kMusicVolumeKey, music_volume_);
  defaults->setBoolForKey(kMusicEnabledKey, music_enabled_);
  using cocos2d::experimental::AudioEngine;
  if (music_audio_id_ >= 0) {
    AudioEngine::setVolume(music_audio_id_, music_volume_);
  }
}

void AudioManager::SetSfxVolume(float volume) {
  sfx_volume_ = std::max(0.0f, std::min(1.0f, volume));
  sfx_enabled_ = sfx_volume_ > 0.0f;
  auto* defaults = cocos2d::UserDefault::getInstance();
  defaults->setFloatForKey(kSfxVolumeKey, sfx_volume_);
  defaults->setBoolForKey(kSfxEnabledKey, sfx_enabled_);
}

void AudioManager::Shutdown() {
  StopMusic();
  cocos2d::experimental::AudioEngine::end();
}

}  // namespace ccg
