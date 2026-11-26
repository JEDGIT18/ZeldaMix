// The Hero's Shade's lines for WW Link (lessons 2-7 give WW items; main
// approved the text 2026-11-21, _cache/orch/SHADE/text_draft.txt). Dusklight's
// MessageService replaces TP's English text of these messages (group 6) while
// WW Link has the lessons (F_SP200, not Switch Link's TP mode); otherwise TP's
// own text shows. TP's boxes, choices and flow are unchanged; the original's
// leading / trailing control tags (TP's per-line camera / sound codes, the
// banner's auto-advance) are kept around the new text. Markup: [A] [B] [L] [X]
// [Y] TP's button icons; [leaf] [hammer] [fire] [ice] [light] the button that
// item is on (an arrow: the button with the bow and that arrow); {r} {/r} red
// on / off; <1> <2> TP's item-box title marks; <p> TP's short pause; | a line
// break (else lines are wrapped at kWrap characters).
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "mod.h"

#include "mods/svc/message.h"
#include "d/d_com_inf_game.h"
#include "ww_link/cutscenes/heros_shade_lessons.h"
#include "ww_link/tp_side_modules.h"

// Dusklight's message service, svc_message (null when the host has none).
IMPORT_SERVICE(MessageService, svc_message);

namespace zm {
// (= WwRingItem 0..4)
enum { kTextLeaf, kTextHammer, kTextFire, kTextIce, kTextLight };

namespace {
// Characters on a line before it wraps.
constexpr size_t kWrap = 33;
// TP's message group of the Shade's lines.
constexpr u16 kGroup = 6;

// One message replaced: its id in kGroup and its WW text.
struct Line {
  u16 id;
  const char* text;  // the WW line (nullptr: TP's own line)
  // the line when he has no bow (arrow lessons 4-7: he is sent back)
  const char* no_bow = nullptr;
};

// clang-format sets the table's opening brace on a line of its own (the long
// dialog lines are whole literals, STYLE.md exception 2), which cpplint reports
// as whitespace/braces. The markers are bare: the one spelling that both
// cpplint and clang-tidy accept (STYLE.md 4.3).
// NOLINTBEGIN
constexpr Line
    kLines[] =
        {
            // LESSON 2: Deku Leaf (review: the Ending Blow, TP's text)
            {6164, "Very well. My second gift to you is..."},
            {6165,
             "The {r}Deku Leaf{/r}! It is yours now, on [leaf]. Let it serve you well!"},
            {6126, "Deku Leaf"},
            {6106,
             "No matter how well-tempered a blade is, a foe who bears a shield will turn it aside."},
            {6107,
             "When facing such a foe, swing the {r}Deku Leaf{/r} with [leaf]. Its gust will knock the fiend off guard."},
            {6108,
             "Use [L] to {r}lock on{/r} to me, then try it! Blow me off my guard with the {r}Deku Leaf{/r}!"},
            {6109,
             "What ails you? {r}Lock on{/r} with [L], then swing the {r}Deku Leaf{/r} with [leaf]!"},
            {6110,
             "Face me squarely and swing the {r}Deku Leaf{/r} with [leaf]!"},
            {6111,
             "After your gust sends your foe reeling, {r}attack{/r} with your sword immediately!"},
            {6113,
             "The {r}Deku Leaf{/r} can also blow an enemy's projectiles back at them."},
            {6114,
             "Would you practice? Then blow my magical attack back at me with the {r}Deku Leaf{/r} [leaf]!"},
            {6115,
             "Swing the {r}Deku Leaf{/r} with [leaf] as my spell draws near to blow it back at me!"},
            {6118,
             "Done! You have earned the second of my gifts, the {r}Deku Leaf{/r}!"},
            {6125,
             "<1>You mastered the {r}Deku Leaf{/r}!<2> <p>Swing it with [leaf] to knock foes off guard and blow projectiles back. Each gust uses magic."},
            // LESSON 3: Skull Hammer (review: the Deku Leaf)
            {6190,
             "But before we begin, I must test you to ensure you have mastered the last gift I gave you, the {r}Deku Leaf{/r}."},
            {6193, "Very well. My third gift to you is..."},
            {6194,
             "The {r}Skull Hammer{/r}! It is yours now, on [hammer]. Let it serve you well!"},
            {6195, "Skull Hammer"},
            {6196,
             "A mere gust is no match for an enemy protected not just by a shield, but by a thick, full-body coat of armor."},
            {6197,
             "No guard can hold against a heavy enough blow. Such foes must be crushed, shield and all."},
            {6198,
             "That is when you take out the {r}Skull Hammer{/r} with [hammer] and bring it down upon your foe with [hammer] again."},
            {6199, "This is the {r}Skull Hammer{/r}! Now, try it!"},
            {6201,
             "Take out the {r}Skull Hammer{/r} with [hammer], then press [hammer] again to bring it down upon me!"},
            {6203,
             "My blade is quick. Strike with the hammer before it finds you!"},
            {6204,
             "Wait for your chance, then smash with the {r}Skull Hammer{/r}! Remember this!"},
            {6205,
             "Hmm... You carry yourself well. But do not forget the weight of that hammer when you swing it."},
            {6206,
             "The third gift, the {r}Skull Hammer{/r}, has been passed on!"},
            {6207,
             "<1>You mastered the {r}Skull Hammer{/r}!<2> <p>Bring it down with [hammer] to smash through the guard of armored foes!"},
            // LESSON 4: Fire Arrows (review: the Skull Hammer)
            {6245, nullptr, "...But you carry no bow."},
            {6246,
             "But before we begin, I must test you to ensure you have mastered the last gift I gave you, the {r}Skull Hammer{/r}.",
             "Return to your world, and come to me again when you have one."},
            {6249, "Very well. My fourth gift to you is..."},
            {6250,
             "{r}Fire Arrows{/r}! They are yours now, on [fire] with your bow. Let them serve you well!"},
            {6251, "Fire Arrows"},
            {6252,
             "Some fully armored enemies move too swiftly in combat for a hammer to find them."},
            {6253,
             "Against such foes, you must first make them flinch with the {r}Deku Leaf{/r}'s gust [leaf]..."},
            {6254,
             "...then, while they reel, loose a {r}Fire Arrow{/r} with [fire] and strike again at once."},
            {6255, "These are {r}Fire Arrows{/r}! Show me!"},
            {6256,
             "As soon as the gust makes me flinch, shoot a {r}Fire Arrow{/r} with [fire] at once!"},
            {6257, "Try it again! Start with the {r}Deku Leaf{/r}!"},
            {6258,
             "What ails you?! First you must make me flinch with the {r}Deku Leaf{/r}!"},
            {6259,
             "What ails you? First you must blow me off guard with the {r}Deku Leaf{/r}'s gust!"},
            {6261,
             "Do not miss your chance to land a {r}Fire Arrow{/r} with [fire] after the gust!"},
            {6262,
             "The fourth gift, the {r}Fire Arrows{/r}, has been passed on!"},
            {6263,
             "<1>You mastered {r}Fire Arrows{/r}!<2> <p>Shoot them from your bow with [fire]. Each one uses a little magic."},
            {6267,
             "Even when your {r}Fire Arrow{/r} lands, you must strike again at once!"},
            {6333,
             "What ails you? Right after your {r}Fire Arrow{/r} strikes is the perfect time to strike again!"},
            {6334, "When your foe reels, do not hesitate to attack!"},
            // LESSON 5: Ice Arrows (review: gust, Fire Arrow, sword)
            {6216, nullptr, "...But you carry no bow."},
            {6217,
             "But before we begin, I must test you to ensure that you have mastered the last gift I gave you, the {r}Fire Arrows{/r}.",
             "Return to your world, and come to me again when you have one."},
            {6220, "Very well. My fifth gift to you is..."},
            {6221,
             "{r}Ice Arrows{/r}! They are yours now, on [ice] with your bow. Let them serve you well!"},
            {6222, "Ice Arrows"},
            {6223,
             "The ways of the sword are known to many creatures, and some have strengthened their guards against gusts and hammers."},
            {6224,
             "Should you encounter such a foe, the {r}Ice Arrows{/r} I give you now are most effective."},
            {6225,
             "Ready your bow with [ice] and wait until your foe is upon you..."},
            {6226,
             "Then, before the enemy can strike, loose an {r}Ice Arrow{/r}."},
            {6227, "There is no defense for this. The cold stops all."},
            {6229,
             "Await your enemy with your bow ready. When I come at you, shoot with [ice]!"},
            {6231,
             "Your sword will not do! Shoot me with an {r}Ice Arrow{/r}!"},
            {6232,
             "Do not hesitate! An {r}Ice Arrow{/r} from [ice] will stop me cold."},
            {6233,
             "Wait until I am nearly upon you, then loose an {r}Ice Arrow{/r}!"},
            {6234,
             "Hmm. A true shot. But do not forget that waiting for your foe leaves your life at risk."},
            {6235,
             "The fifth gift, the {r}Ice Arrows{/r}, has been passed on!"},
            {6236,
             "<1>You mastered {r}Ice Arrows{/r}!<2> <p>Shoot them from your bow with [ice]. Each one uses a little magic."},
            // LESSON 6: Light Arrows (review: the Ice Arrow)
            {6275, nullptr, "...But you carry no bow."},
            {6276,
             "But before we begin, I must test you to ensure you have mastered the last gift I gave you, the {r}Ice Arrows{/r}.",
             "Return to your world, and come to me again when you have one."},
            {6279, "Very well. My sixth gift to you is..."},
            {6280,
             "{r}Light Arrows{/r}! They are yours now, on [light] with your bow. Let them serve you well!"},
            {6281, "Light Arrows"},
            {6282,
             "My blade has shown you many tricks, but the light of the gods is the surest weapon against evil."},
            {6283,
             "{r}Light Arrows{/r} carry that light. A single one can fell foes that no blade could."},
            {6284, "These are {r}Light Arrows{/r}!"},
            {6285,
             "Shoot one at me with [light]! {r}Light Arrows{/r} use more magic than the others."},
            {6286, "You cannot defend while you aim."},
            {6287,
             "Carefully take aim, then loose a {r}Light Arrow{/r} with [light]!"},
            {6288,
             "What ails you?! Draw your bow with [light] and shoot me with a {r}Light Arrow{/r}!"},
            {6289,
             "What has become of your aim? Keep your eyes on me and shoot!"},
            {6291, "Do not forget the power you just let fly!"},
            {6292,
             "The sixth gift, the {r}Light Arrows{/r}, has been passed on!"},
            {6293,
             "<1>You mastered {r}Light Arrows{/r}!<2> <p>Shoot them from your bow with [light]. Each one uses more magic than the others."},
            // LESSON 7: Hurricane Spin (review: the Light Arrow); learned at
            // 6311, no item
            {6306, nullptr, "...But you carry no bow."},
            {6307,
             "Then before we begin...I will test you to ensure you have mastered the last gift I gave you, the {r}Light Arrows{/r}.",
             "Return to your world, and come to me again when you have one."},
            {6310, "Very well. My final gift is..."},
            {6311, "The {r}Hurricane Spin{/r}! Let it be hewn into your mind!"},
            {6312, "Final Skill: Hurricane Spin"},
            {6315,
             "You draw that power from your {r}magic{/r}. Hold [B] to charge a spin attack, and keep holding until the power surges."},
            {6318,
             "Quickly now! Hold [B] until the power surges through your blade, then release!"},
            {6320, "You may be able to perform a spin attack easily, but for the {r}Hurricane Spin{/r} you must keep charging longer."},
            {6322,
             "I will repeat this once more: this technique draws on your {r}magic{/r}. Without it, your spin is only a spin."},
            {6323,
             "The final hidden skill, the {r}Hurricane Spin{/r}, has been passed on!"},
            {6324,
             "<1>You learned the {r}Hurricane Spin{/r}!<2> <p>Hold [B] to charge a spin attack, keep holding, then release. It uses magic."},
            {6247, nullptr, "Until then, farewell."},
            {6218, nullptr, "Until then, farewell."},
            {6277, nullptr, "Until then, farewell."},
            {6308, nullptr, "Until then, farewell."},
            // the Shade's general lines in his WW lessons: "gifts" where TP
            // says "hidden skills" (main 2026-11-21)
            {6121,
             "Grow powerful. Test your courage. And when you find that you need another gift to overcome the threats that face you..."},
            {6157,
             "You have a little more of the look of a hero than you did before... Do you feel ready to earn your next gift?"},
            {6186,
             "Do you feel ready to earn another gift to steel yourself for the forthcoming battles against more powerful foes?"},
            {6208, "There are still {r}four{/r} gifts for you to earn."},
            {6209,
             "Do not neglect your daily training between now and the time you come to earn the next gift!"},
            // (4 rows at kWrap: the longer line ran onto a 5th row = a page of
            // its own)
            {6212,
             "At last, my gifts enter the realm of true secrecy. They are forgotten ways that do not leave our bloodline."},
            {6213,
             "Among the gifts I shall be giving you are some that may even endanger you... Do you feel ready to receive them?"},
            {6237, "There are still {r}two{/r} gifts for you to earn..."},
            {6241,
             "This next is the greatest of the gifts I have given you to this point, and it may test the limits of your endurance..."},
            {6264, "There are still {r}three{/r} gifts for you to earn."},
            {6265,
             "Do not neglect your daily training between now and the time you come to earn the next gift!"},
            {6270, "...There are but a few gifts left for me to give you."},
            {6271,
             "I have warned you of this before, but if you fail to master the gift I am about to give you, your life may be forfeit..."},
            {6272, "Do you still wish to master this gift?"},
            {6294,
             "There is but {r}one{/r} gift left for me to pass on to you."},
            {6325, "You have at last earned all of my gifts."},
            {6331,
             "But the gift I am about to give you calls for a shield at your side..."},
};
// NOLINTEND

// Appends one TP message control tag: 0x1A, its length, group, type, args.
void Tag(std::vector<u8>& o, u8 group, u16 type,
         std::initializer_list<u8> args) {
  o.push_back(0x1A);
  o.push_back(static_cast<u8>(5 + args.size()));
  o.push_back(group);
  o.push_back(static_cast<u8>(type >> 8));
  o.push_back(static_cast<u8>(type));
  for (u8 a : args) {
    o.push_back(a);
  }
}
// (15 X, 16 Y, else that tag)
void Button(std::vector<u8>& o, int b) {
  Tag(o, 0, b == 0 ? 15 : b == 1 ? 16 : b, {});
}

// TP's control tags at the start and the end of the original (tag runs only)
size_t LeadTags(const u8* t, size_t n) {
  size_t i = 0;
  while (i + 1 < n && t[i] == 0x1A && t[i + 1] >= 2 && i + t[i + 1] <= n) {
    i += t[i + 1];
  }
  return i;
}

// Returns the new message: l.text with its markup turned into TP's tags and
// wrapped, between the original's leading and trailing control tags.
std::vector<u8> Build(const Line& l, const u8* orig, size_t orig_size) {
  std::vector<u8> o;
  const size_t lead = LeadTags(orig, orig_size);
  o.insert(o.end(), orig, orig + lead);
  // trailing tags: the last tag run before the end (TP's banner auto-advance,
  // the choice's await)
  size_t end = orig_size;
  while (end > 0 && orig[end - 1] == 0) {
    --end;
  }
  size_t tail_start = end;
  for (size_t i = lead; i < end;) {
    if (orig[i] == 0x1A && i + 1 < end && orig[i + 1] >= 2) {
      const size_t j = i + orig[i + 1];
      bool all_tags = true;
      for (size_t k = j; k < end;) {
        if (orig[k] != 0x1A || k + 1 >= end || orig[k + 1] < 2) {
          all_tags = false;
          break;
        }
        k += orig[k + 1];
      }
      if (all_tags) {
        tail_start = i;
        break;
      }
      i = j;
    } else {
      ++i;
    }
  }
  // the text, wrapped (counted in shown characters; a button icon counts 2)
  size_t col = 0;
  // index in o of the last space on this line
  size_t last_space = std::string::npos;
  size_t lines = 1;
  auto newline = [&] {
    col = 0;
    last_space = std::string::npos;
    ++lines;
  };
  for (const char* p = l.text; *p;) {
    if (*p == '|') {
      o.push_back('\n');
      newline();
      ++p;
      continue;
    }
    if (*p == '{') {
      if (std::strncmp(p, "{r}", 3) == 0) {
        Tag(o, 0xFF, 0, {1});
        p += 3;
        continue;
      }
      if (std::strncmp(p, "{/r}", 4) == 0) {
        Tag(o, 0xFF, 0, {0});
        p += 4;
        continue;
      }
    }
    if (*p == '<') {
      if (std::strncmp(p, "<1>", 3) == 0) {
        Tag(o, 0, 1, {});
        p += 3;
        continue;
      }
      if (std::strncmp(p, "<2>", 3) == 0) {
        Tag(o, 0, 2, {});
        p += 3;
        continue;
      }
      if (std::strncmp(p, "<p>", 3) == 0) {
        Tag(o, 0, 7, {0, 10});
        p += 3;
        continue;
      }
    }
    if (*p == '[') {
      const char* e = std::strchr(p, ']');
      const std::string k = e ? std::string(p + 1, e) : "";
      int b = -2;
      if (k == "A") {
        b = 10;
      } else if (k == "B") {
        b = 11;
      } else if (k == "L") {
        b = 13;
      } else if (k == "X") {
        b = 0;
      } else if (k == "Y") {
        b = 1;
      } else {
        static const char* s_items[] = {"leaf", "hammer", "fire", "ice",
                                        "light"};
        for (int i = 0; i < 5; ++i) {
          if (k == s_items[i]) {
            b = ShadeItemButton(i);
            if (b < 0) {
              b = 1;
            }
          }
        }
      }
      if (b != -2 && e) {
        Button(o, b);
        col += 2;
        p = e + 1;
        continue;
      }
    }
    if (*p == ' ') {
      last_space = o.size();
    }
    o.push_back(static_cast<u8>(*p));
    ++col;
    ++p;
    if (col > kWrap && last_space != std::string::npos) {
      o[last_space] = '\n';
      // (the characters after the break start the new line)
      size_t after = 0;
      for (size_t i = last_space + 1; i < o.size(); ++i) {
        if (o[i] == 0x1A && i + 1 < o.size()) {
          i += o[i + 1] - 1;
          after += 2;
        } else {
          ++after;
        }
      }
      col = after;
      last_space = std::string::npos;
      ++lines;
    }
  }
  if (lines > 4) {
    zm::Dev("shade text: message {} has {} lines", l.id, lines);
  }
  o.insert(o.end(), orig + tail_start, orig + end);
  o.push_back(0);
  return o;
}

// The messages built, by id: the text handed to Dusklight lives here.
std::map<u16, std::vector<u8>> g_built;

// Dusklight's override callback for one line (user: its Line). Returns false
// to show TP's own text.
bool OnMessage(ModContext*, const MessageOverrideContext* m,
               MessageTextData* out, void* user) {
  const Line& l = *static_cast<const Line*>(user);
  if (!ShadeWwLessons() || out == nullptr || m == nullptr) {
    return false;
  }
  const bool no_bow =
      l.no_bow != nullptr && !ShadeBowOwned() && ShadeBowLesson();
  if (!no_bow && l.text == nullptr) {
    return false;
  }
  Line use = l;
  use.text = no_bow ? l.no_bow : l.text;
  std::vector<u8>& b = g_built[l.id];
  b = Build(use, m->original_text, m->original_text_size);
  out->text = b.data();
  out->text_size = b.size();
  return true;
}
}  // namespace

// Registers the override of every line in kLines (failures go to dev.log).
void InstallShadeText() {
  if (svc_message == nullptr) {
    zm::Dev("shade text: no message service");
    return;
  }
  int n = 0;
  for (const Line& l : kLines) {
    MessageOverrideHandle h{};
    if (svc_message->override_message_fn(mod_ctx, kGroup, l.id,
                                         MESSAGE_LANGUAGE_ENGLISH, OnMessage,
                                         const_cast<Line*>(&l), &h) == MOD_OK) {
      ++n;
    } else {
      zm::Dev("shade text: could not override message {}", l.id);
    }
  }
  zm::Dev("shade text: {} lines ready", n);
}
}  // namespace zm
