#include "audio/AudioManager.h"

#include <algorithm>

#include "cocos2d.h"
#include "audio/include/SimpleAudioEngine.h"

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
  PlayMusic("audio/bgm/menu.wav");
}

void AudioManager::PlayBattleMusic() {
  PlayMusic("audio/bgm/battle.wav");
}

void AudioManager::PlayMusic(const std::string& path) {
  if (!music_enabled_) {
    return;
  }
  auto* files = cocos2d::FileUtils::getInstance();
  if (!files->isFileExist(path)) {
    return;
  }

  auto* engine = CocosDenshion::SimpleAudioEngine::getInstance();
  if (current_music_ == path && engine->isBackgroundMusicPlaying()) {
    return;
  }

  engine->playBackgroundMusic(path.c_str(), true);
  engine->setBackgroundMusicVolume(music_volume_);
  current_music_ = path;
}

void AudioManager::StopMusic() {
  auto* engine = CocosDenshion::SimpleAudioEngine::getInstance();
  engine->stopBackgroundMusic();
  current_music_.clear();
}

void AudioManager::PauseMusic() {
  auto* engine = CocosDenshion::SimpleAudioEngine::getInstance();
  engine->pauseBackgroundMusic();
}

void AudioManager::ResumeMusic() {
  if (!music_enabled_) {
    return;
  }
  auto* engine = CocosDenshion::SimpleAudioEngine::getInstance();
  engine->resumeBackgroundMusic();
}

void AudioManager::PlaySfx(const std::string& path) {
  if (!sfx_enabled_) {
    return;
  }
  auto* files = cocos2d::FileUtils::getInstance();
  if (!files->isFileExist(path)) {
    return;
  }
  auto* engine = CocosDenshion::SimpleAudioEngine::getInstance();
  engine->playEffect(path.c_str());
  engine->setEffectsVolume(sfx_volume_);
}

void AudioManager::PlayCard() {
  PlaySfx("audio/sfx/card.wav");
}

void AudioManager::PlayHit() {
  PlaySfx("audio/sfx/hit.wav");
}

void AudioManager::PlayBlock() {
  PlaySfx("audio/sfx/block.wav");
}

void AudioManager::PlayVictory() {
  PlaySfx("audio/sfx/victory.wav");
}

void AudioManager::PlayDefeat() {
  PlaySfx("audio/sfx/defeat.wav");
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
  auto* engine = CocosDenshion::SimpleAudioEngine::getInstance();
  engine->setBackgroundMusicVolume(music_volume_);
}

void AudioManager::SetSfxVolume(float volume) {
  sfx_volume_ = std::max(0.0f, std::min(1.0f, volume));
  sfx_enabled_ = sfx_volume_ > 0.0f;
  auto* defaults = cocos2d::UserDefault::getInstance();
  defaults->setFloatForKey(kSfxVolumeKey, sfx_volume_);
  defaults->setBoolForKey(kSfxEnabledKey, sfx_enabled_);
  auto* engine = CocosDenshion::SimpleAudioEngine::getInstance();
  engine->setEffectsVolume(sfx_volume_);
}

void AudioManager::Shutdown() {
  StopMusic();
  CocosDenshion::SimpleAudioEngine::end();
}

}  // namespace ccg
