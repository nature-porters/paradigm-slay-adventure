#pragma once

#include <string>

namespace ccg {

// 全局音频入口：菜单/战斗 BGM 与战斗音效。
// 所有场景只调用这里，不直接碰 SimpleAudioEngine。
class AudioManager {
 public:
  static AudioManager& Get();

  void PlayMenuMusic();
  void PlayBattleMusic();
  void StopMusic();
  void PauseMusic();
  void ResumeMusic();

  void PlayCard();
  void PlayHit();
  void PlayBlock();
  void PlayVictory();
  void PlayDefeat();

  void SetMusicEnabled(bool enabled);
  void SetSfxEnabled(bool enabled);
  void SetMusicVolume(float volume);
  void SetSfxVolume(float volume);
  bool music_enabled() const { return music_enabled_; }
  bool sfx_enabled() const { return sfx_enabled_; }
  float music_volume() const { return music_volume_; }
  float sfx_volume() const { return sfx_volume_; }

  void Shutdown();

 private:
  AudioManager();

  void PlayMusic(const std::string& path);
  void PlaySfx(const std::string& path);

  std::string current_music_;
  int music_audio_id_ = -1;
  bool music_enabled_ = true;
  bool sfx_enabled_ = true;
  float music_volume_ = 0.35f;
  float sfx_volume_ = 0.65f;
};

}  // namespace ccg
