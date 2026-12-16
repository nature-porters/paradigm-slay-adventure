// =============================================================================
// 文件：Classes/ui/CardDemoScene.cpp
// 负责人：B
//
// 卡牌自测场景：把"逻辑层能跑"升级成"引擎里能看见"。
// 它只调用 B 自己的接口（CardManager / CharacterDatabase / DeckManager / CardView），
// 不碰 A 的 BattleManager，也不碰 D 的场景栈——所以 B 可以独立验证，不用等别人。
//
// 自测步骤（对应 docs/03 第 10 节）：
//   1. 起手 5 张，手牌区出现 5 张卡面；
//   2. 能量够的牌亮色、不够的置灰但仍可点（点了给提示，能量不变）；
//   3. 打出的牌进弃牌堆，费用从能量里扣；
//   4. 结束回合：手牌清空、能量回满、重新抽 5 张；
//   5. 抽牌堆空了自动把弃牌堆洗回来（HUD 上的抽/弃/消耗数量会变）。
// =============================================================================
#include "ui/CardDemoScene.h"

#include <algorithm>
#include <fstream>
#include <string>

#include "cards/Card.h"
#include "ui/CardView.h"

USING_NS_CC;

namespace ccg {

namespace {

constexpr const char* kCjkFont = "Microsoft YaHei";

// 手牌布局
constexpr float kCardSpacing = 124.0f;
constexpr float kHandY = 158.0f;

// 日志保留几行
constexpr std::size_t kLogLines = 7;

// 依次尝试的资源相对路径。
//   从 VS 启动：工作目录 = 仓库根 → Resources/data/cards.json
//   双击 exe：  Resources 被拷到 exe 旁边 → data/cards.json
const char* const kDataPathCandidates[] = {
    "Resources/data/",
    "data/",
    "../Resources/data/",
    "../../Resources/data/",
};

std::string JoinPath(const std::string& dir, const char* file) {
  return dir + file;
}

// -----------------------------------------------------------------------------
// 卡面素材映射
//
// SpireShadow 那套图是按"另一套卡"画的，文件名是拼音，和 cards.json 的 id
// 不是一一对应。这里只映射语义能对上的几张，对不上的继续用色块卡面，
// 免得给"铁壁"贴一张狼的图。
//
// 想改映射只动这张表；想给全部卡配图，把对不上的也加进来即可。
// -----------------------------------------------------------------------------
struct CardArtEntry {
  const char* def_id;
  const char* path;
};

const CardArtEntry kCardArt[] = {
    {"strike", "cards/art/daji.png"},                    // 打击
    {"defend", "cards/art/fangyu.png"},                  // 防御
    {"heavy_blow", "cards/art/mengji.png"},              // 猛击 → 重击
    {"twin_strike", "cards/art/shaungchongdaji.png"},    // 双重打击 → 连击
    {"iron_slam", "cards/art/jinggangbi.png"},           // 金刚臂 → 铁拳
};

const char* ArtFor(const CardDefId& id) {
  for (const CardArtEntry& entry : kCardArt) {
    if (id == entry.def_id) return entry.path;
  }
  return nullptr;
}

}  // namespace

cocos2d::Scene* CardDemoScene::createScene() {
  CardDemoScene* scene = new (std::nothrow) CardDemoScene();
  if (scene && scene->init()) {
    scene->autorelease();
    return scene;
  }
  CC_SAFE_DELETE(scene);
  return nullptr;
}

bool CardDemoScene::init() {
  if (!Scene::init()) return false;

  BuildUi();
  WriteSelfTest("boot");  // 先记一笔：证明场景起来了，再谈内容加载

  if (!LoadContent()) {
    // 加载失败也把原因显示在屏幕上，别只留个黑屏。
    Log("[失败] 内容加载失败，见上方提示");
    WriteSelfTest("load_failed");
    return true;
  }

  BuildHandArea();

  // 起手：铁壁 5 打击 + 4 防御 + 1 重击，先洗牌再抽 5 张。
  const CharacterDef* def = characters_.Get(character_id_);
  if (def) {
    max_energy_ = def->max_energy;
    energy_ = max_energy_;
    deck_.Init(def->starting_deck, cards_, rng_);
    const bool ok = deck_.Draw(kStartingHand);
    Log("开局：角色 " + def->name + "，起手抽 " + std::to_string(kStartingHand) +
        " 张" + (ok ? "" : "（牌不够，提前停止）"));
  }
  RefreshHand();
  WriteSelfTest("init");

  // 自测用：2 秒后把画面存成 png（在可写目录），方便直接交截图。
  scheduleOnce(CC_SCHEDULE_SELECTOR(CardDemoScene::SaveScreenshot), 2.0f);

  return true;
}

// -----------------------------------------------------------------------------
// 启动：加载内容
// -----------------------------------------------------------------------------

bool CardDemoScene::LoadContent() {
  // 关键：isFileExist 走的是引擎的资源搜索路径（会自动补 Resources/ 前缀），
  // 但 CardManager::LoadFromJson 用的是 std::ifstream，只认真实文件系统路径。
  // 两者不是一回事，所以这里必须先把逻辑路径解析成绝对路径再交给加载器，
  // 否则会出现"文件明明存在、加载却失败"。
  std::string data_dir;
  for (const char* candidate : kDataPathCandidates) {
    const std::string probe = JoinPath(candidate, "cards.json");
    if (!FileUtils::getInstance()->isFileExist(probe)) continue;

    const std::string resolved =
        FileUtils::getInstance()->fullPathForFilename(probe);
    if (resolved.empty() || !FileUtils::getInstance()->isFileExist(resolved)) {
      continue;
    }
    // 截到目录（保留结尾的分隔符）
    const std::size_t slash = resolved.find_last_of("/\\");
    data_dir = (slash == std::string::npos) ? std::string()
                                            : resolved.substr(0, slash + 1);
    break;
  }
  if (data_dir.empty()) {
    Log("[失败] 找不到 cards.json。请确认 Resources/data 存在，");
    Log("       或从仓库根目录启动程序。");
    return false;
  }
  Log("资源目录：" + data_dir);

  std::string error;
  if (!cards_.LoadFromJson(JoinPath(data_dir, "cards.json"), &error)) {
    Log("[失败] cards.json：" + error);
    return false;
  }
  Log("卡池加载完成：" + std::to_string(cards_.AllCardIds().size()) + " 张");

  if (!characters_.LoadFromJson(JoinPath(data_dir, "characters.json"), &error)) {
    Log("[失败] characters.json：" + error);
    return false;
  }
  cards_.SetCharacterDatabase(&characters_);

  const std::vector<CharacterId> ids = characters_.ids();
  std::string id_text;
  for (std::size_t i = 0; i < ids.size(); ++i) {
    if (i > 0) id_text += " / ";
    id_text += ids[i];
  }
  Log("角色加载完成：" + std::to_string(ids.size()) + " 个（" + id_text + "）");

  // 校验：初始牌组和卡池里的 id 在 cards.json 里都存在。
  // 这是 B 的加载器最容易配错的地方，顺手在界面上证明一次。
  for (const auto& id : ids) {
    if (!cards_.ValidateCharacterCards(id, &error)) {
      Log("[警告] " + id + "：" + error);
    }
  }

  return true;
}

// -----------------------------------------------------------------------------
// 界面骨架
// -----------------------------------------------------------------------------

void CardDemoScene::BuildUi() {
  const Size visible = Director::getInstance()->getVisibleSize();
  const Vec2 origin = Director::getInstance()->getVisibleOrigin();

  // 背景：有素材就铺满，没有就退回深色底。
  if (Sprite* bg = Sprite::create("ui/battle/battle_bg.png")) {
    bg_loaded_ = true;
    const Size s = bg->getContentSize();
    if (s.width > 0 && s.height > 0) {
      const float scale =
          std::max(visible.width / s.width, visible.height / s.height);
      bg->setScale(scale);
    }
    bg->setPosition(origin + Vec2(visible.width / 2, visible.height / 2));
    addChild(bg, -2);

    // 压一层暗色，保证标题/日志/卡牌文字在任何背景上都读得清
    auto shade = LayerColor::create(Color4B(0, 0, 0, 130));
    shade->setContentSize(visible);
    shade->setPosition(origin);
    addChild(shade, -1);
  } else {
    auto solid = LayerColor::create(Color4B(24, 26, 34, 255));
    solid->setContentSize(visible);
    solid->setPosition(origin);
    addChild(solid, -1);
  }

  auto title = Label::createWithSystemFont(
      "B · 卡牌系统接入 Cocos（自测场景）", kCjkFont, 30);
  title->setPosition(origin + Vec2(visible.width / 2, visible.height - 36));
  addChild(title, 1);

  hud_label_ = Label::createWithSystemFont("", kCjkFont, 18);
  hud_label_->setPosition(origin + Vec2(visible.width / 2, visible.height - 72));
  addChild(hud_label_, 1);

  hint_label_ = Label::createWithSystemFont(
      "点手牌打出 · 点「结束回合」弃掉手牌并重抽", kCjkFont, 14);
  hint_label_->setPosition(origin + Vec2(visible.width / 2, 24));
  hint_label_->setTextColor(Color4B(150, 150, 165, 255));
  addChild(hint_label_, 1);

  // 日志：左上角，按行往下排
  log_label_ = Label::createWithSystemFont("", kCjkFont, 14);
  log_label_->setAnchorPoint(Vec2(0.0f, 1.0f));
  log_label_->setPosition(origin + Vec2(24, visible.height - 104));
  log_label_->setAlignment(TextHAlignment::LEFT);
  log_label_->setTextColor(Color4B(190, 200, 215, 255));
  addChild(log_label_, 1);

  // 按钮
  auto make_button = [this](const char* text,
                            const std::function<void(Ref*)>& on_click) {
    auto label = Label::createWithSystemFont(text, kCjkFont, 20);
    auto item = MenuItemLabel::create(label, on_click);
    return item;
  };

  auto draw_item = make_button("抽 1 张", CC_CALLBACK_1(CardDemoScene::OnDrawOne, this));
  auto end_item = make_button("结束回合", CC_CALLBACK_1(CardDemoScene::OnEndTurn, this));
  auto quit_item = make_button("退出", CC_CALLBACK_1(CardDemoScene::OnQuit, this));

  auto menu = Menu::create(draw_item, end_item, quit_item, nullptr);
  menu->alignItemsHorizontallyWithPadding(48.0f);
  menu->setPosition(origin + Vec2(visible.width / 2, 62));
  addChild(menu, 2);

  // ESC 退出，省得每次点按钮
  auto keyboard = EventListenerKeyboard::create();
  keyboard->onKeyPressed = [](EventKeyboard::KeyCode code, Event* /*event*/) {
    if (code == EventKeyboard::KeyCode::KEY_ESCAPE) {
      Director::getInstance()->end();
    }
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(keyboard, this);
}

void CardDemoScene::BuildHandArea() {
  const Size visible = Director::getInstance()->getVisibleSize();
  const Vec2 origin = Director::getInstance()->getVisibleOrigin();

  hand_layer_ = Node::create();
  hand_layer_->setPosition(origin);
  addChild(hand_layer_, 3);
  (void)visible;
}

// -----------------------------------------------------------------------------
// 手牌
// -----------------------------------------------------------------------------

const Card* CardDemoScene::Prototype(const CardDefId& id) const {
  return cards_.GetPrototype(id);
}

CardView* CardDemoScene::FindView(int instance_id) const {
  for (CardView* view : hand_views_) {
    if (view && view->instance_id() == instance_id) return view;
  }
  return nullptr;
}

void CardDemoScene::RefreshHand() {
  if (!hand_layer_) return;

  for (CardView* view : hand_views_) {
    if (view) view->removeFromParent();
  }
  hand_views_.clear();

  const std::vector<CardInstance>& hand = deck_.hand();
  const Size visible = Director::getInstance()->getVisibleSize();
  const float total_width = kCardSpacing * static_cast<float>(hand.size() - 1);
  const float start_x = visible.width / 2 - total_width / 2;

  for (std::size_t i = 0; i < hand.size(); ++i) {
    const Card* def = Prototype(hand[i].def_id);
    if (!def) {
      Log("[警告] 卡池里没有 " + hand[i].def_id);
      continue;
    }

    CardView* view = CardView::create();
    if (!view) continue;
    view->Bind(hand[i], *def);

    // 有素材的卡用整张卡面图，没素材的继续用色块卡面。
    if (const char* art = ArtFor(hand[i].def_id)) {
      view->SetFullCardTexture(art);
    }

    view->setPosition(Vec2(start_x + kCardSpacing * static_cast<float>(i), kHandY));

    const int cost = std::max(0, def->cost() + hand[i].cost_delta);
    view->SetPlayable(!def->unplayable() && energy_ >= cost);
    view->on_tap = [this](int id) { OnCardTapped(id); };

    hand_layer_->addChild(view);
    hand_views_.push_back(view);
  }

  UpdateHud();
}

void CardDemoScene::OnCardTapped(int instance_id) {
  if (input_locked_) return;  // 动画没播完，别重复结算

  CardInstance instance;
  if (!deck_.FindInHand(instance_id, &instance)) {
    Log("这张牌已经不在手牌里了");
    return;
  }

  const Card* def = Prototype(instance.def_id);
  if (!def) {
    Log("[警告] 卡池里没有 " + instance.def_id);
    return;
  }

  // 与 CardManager::ValidatePlay 同口径的两条最常见拒绝：
  // 不可打出的牌（状态/诅咒）与能量不足。拒绝时零副作用。
  if (def->unplayable()) {
    Log("拒绝：" + def->name() + " 无法打出（状态牌/诅咒）");
    return;
  }

  const int cost = std::max(0, def->cost() + instance.cost_delta);
  if (energy_ < cost) {
    Log("拒绝：能量不足，" + def->name() + " 需要 " + std::to_string(cost) +
        "，当前 " + std::to_string(energy_));
    return;
  }

  CardView* view = FindView(instance_id);
  if (!view) return;

  input_locked_ = true;
  energy_ -= cost;
  UpdateHud();

  const CardDefId def_id = instance.def_id;
  const bool exhausts = def->exhausts();
  const bool is_power = def->type() == CardType::kPower;
  const std::string card_name = def->name();

  view->PlayToCenter([this, instance, def_id, exhausts, is_power, card_name, cost]() {
    // 能力牌不进任何牌堆；带"消耗"的进消耗堆；其余进弃牌堆。
    if (is_power) {
      deck_.RemoveFromHand(instance.instance_id);
    } else if (exhausts) {
      deck_.Exhaust(instance.instance_id);
    } else {
      deck_.Discard(instance.instance_id);
    }
    Log("打出 " + card_name + "（" + std::to_string(cost) + " 费，" + def_id + "）");
    input_locked_ = false;
    RefreshHand();
    WriteSelfTest("played");
  });
}

void CardDemoScene::OnDrawOne(cocos2d::Ref* /*sender*/) {
  if (input_locked_) return;
  const bool ok = deck_.Draw(1);
  Log(ok ? "抽了 1 张" : "抽牌失败：抽牌堆和弃牌堆都空了（或手牌已满 10 张）");
  RefreshHand();
}

void CardDemoScene::OnEndTurn(cocos2d::Ref* /*sender*/) {
  if (input_locked_) return;

  const int discarded = static_cast<int>(deck_.hand().size());
  deck_.DiscardHand();
  energy_ = max_energy_;
  const bool ok = deck_.Draw(kDrawPerTurn);

  Log("结束回合：弃掉 " + std::to_string(discarded) + " 张，能量回满，抽 " +
      std::to_string(kDrawPerTurn) + " 张" + (ok ? "" : "（牌不够，提前停止）"));
  RefreshHand();
  WriteSelfTest("end_turn");
}

void CardDemoScene::OnQuit(cocos2d::Ref* /*sender*/) {
  Director::getInstance()->end();
}

// -----------------------------------------------------------------------------
// HUD 与日志
// -----------------------------------------------------------------------------

void CardDemoScene::UpdateHud() {
  if (!hud_label_) return;

  std::string text = "角色 " + character_id_ + "   能量 " +
                     std::to_string(energy_) + "/" + std::to_string(max_energy_) +
                     "   手牌 " + std::to_string(deck_.hand().size()) +
                     "   抽牌堆 " + std::to_string(deck_.draw_count()) +
                     "   弃牌堆 " + std::to_string(deck_.discard_count()) +
                     "   消耗堆 " + std::to_string(deck_.exhaust_count());
  hud_label_->setString(text);
}

void CardDemoScene::Log(const std::string& line) {
  log_lines_.push_back(line);
  while (log_lines_.size() > kLogLines) log_lines_.erase(log_lines_.begin());

  if (!log_label_) return;
  std::string text;
  for (std::size_t i = 0; i < log_lines_.size(); ++i) {
    if (i > 0) text += "\n";
    text += log_lines_[i];
  }
  log_label_->setString(text);
}

void CardDemoScene::SaveScreenshot(float /*dt*/) {
  // 可写目录（Windows 下是 %LOCALAPPDATA%\paradigm-slay-adventure\）默认不存在，
  // 不先建出来 captureScreen 会静默失败——第一版就踩了这个坑。
  const std::string writable = FileUtils::getInstance()->getWritablePath();
  if (!writable.empty()) {
    FileUtils::getInstance()->createDirectory(writable);
  }

  utils::captureScreen(
      [](bool ok, const std::string& file) {
        if (ok) {
          CCLOG("[CardDemoScene] 截图已保存：%s", file.c_str());
        } else {
          CCLOG("[CardDemoScene] 截图保存失败");
        }
      },
      "card_demo.png");
}

void CardDemoScene::WriteSelfTest(const char* tag) {
  // 先写当前目录；写不进去（比如目录只读）再退到 %TEMP%。
  std::ofstream out("card_demo_selftest.log", std::ios::app);
  if (!out) {
    if (const char* tmp = std::getenv("TEMP")) {
      out.open(std::string(tmp) + "/card_demo_selftest.log", std::ios::app);
    }
  }
  if (!out) return;

  out << "=== " << tag << " ===\n";

  // 资源查找诊断：这几个路径分别能不能找到，一次说清。
  for (const char* candidate : kDataPathCandidates) {
    const std::string probe = JoinPath(candidate, "cards.json");
    out << "probe " << probe << " -> "
        << (FileUtils::getInstance()->isFileExist(probe) ? "yes" : "no") << "\n";
  }

  out << "card_defs=" << cards_.AllCardIds().size()
      << " characters=" << characters_.ids().size() << "\n";
  out << "hand=" << deck_.hand().size()
      << " draw=" << deck_.draw_count()
      << " discard=" << deck_.discard_count()
      << " exhaust=" << deck_.exhaust_count()
      << " energy=" << energy_ << "/" << max_energy_ << "\n";
  out << "card_views=" << hand_views_.size()
      << " bg=" << (bg_loaded_ ? "loaded" : "missing") << "\n";
  for (CardView* view : hand_views_) {
    if (!view) continue;
    const Card* def = Prototype(view->def_id());
    out << "  view instance=" << view->instance_id()
        << " def=" << view->def_id()
        << " name=" << (def ? def->name() : std::string("?"))
        << " art="
        << (view->full_card_texture().empty() ? std::string("-")
                                              : view->full_card_texture())
        << (view->full_card_texture().empty()
                ? ""
                : (view->full_card_texture_loaded() ? " [loaded]" : " [LOAD FAILED]"))
        << "\n";
  }
  out.flush();
}

}  // namespace ccg
