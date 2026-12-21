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
  bool music_enabled() const { return music_enabled_; }
  bool sfx_enabled() const { return sfx_enabled_; }

  void Shutdown();

 private:
  AudioManager();

  void PlayMusic(const std::string& path);
  void PlaySfx(const std::string& path);

  std::string current_music_;
  bool music_enabled_ = true;
  bool sfx_enabled_ = true;
};

}  // namespace ccg
