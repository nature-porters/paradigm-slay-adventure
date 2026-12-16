# Resources/images/battle

放战斗界面的图片资源：

```
blood_fill.png      血条填充
blood_bg.png        血条底
energy_orb.png      能量球
intent_attack.png   攻击意图
intent_defend.png   防御意图
intent_buff.png     强化意图
intent_debuff.png   削弱意图
```

命名统一小写下划线，代码里用：

```cpp
cocos2d::Sprite::create("images/battle/intent_attack.png");
```

没有美术时先用纯色块代替，不要阻塞逻辑。
