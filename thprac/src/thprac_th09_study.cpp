// ※ Claudeに制作してもらったお手本のthpracを教科書代わりに使ってコメントで解説を書いている
// ※ まだ理解が完全ではなく、人間に読み辛いところもあるので少しずつ修正中
//  前提 32bitのレジスタ知識
//  用途固定：アドレスが入る
//  Eip  次の命令のアドレス
//  Esp  一時的な値を保存しているスタックのアドレス
//  なんでも入る：関数が戻ってきたときに別の値になっている
//  eax  計算途中の値、関数の戻り値はここに入れて返す
//  ecx  計算途中の値、this を渡す際や繰り返しの回数に使う
//  edx  計算途中の値、eax の補助（掛け算・割り算の上半分や余り）
//  なんでも入る：呼ばれた側が使う場合はスタックに避難してから使い、戻る前に元の値に戻す
//  ebx  関数をまたいで持っておきたい値
//  esi  関数をまたいで持っておきたい値、コピーの「元」の番地によく使う
//  edi  関数をまたいで持っておきたい値、コピーの「先」の番地によく使う
//  ebp  その関数のスタックの「基準の位置」を覚えるのに使うことが多い
//  eflags 直前の比較や計算結果

// thprac の花映塚用ファイル、本家にストーリーモードの開始時メニューやタブによるミス数表示などを足している
// 慣例には基づきつつ、C++ Core Guidelines やベストプラクティスを参考に出来る限りモダンな書き方にしている
// https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines
// hitbox と付く cpp ファイルは判定表示機能があるが、本家プルリク用の勉強材料にするのはこちら
//
// ■ thprac の概要
//   ゲームの決まったアドレスに「フック」を掛け、ゲームがその命令まで来たときにこちらの関数を呼ばせる
//   開始時メニューで選んだ値をステージが始まる所でゲームのメモリへ書く
//   通し中は無敵などのスイッチに従ってゲームの処理の一部を飛ばす
//
// ■ プログラムの大まかな順番
//   ┌─ 土台                     アドレスと、そこにある値の型を結び付ける
//   ├─ ゲームの中の構造体       ゲームのメモリの並びに名前を付ける
//   ├─ アドレス                 ゲームの変数・関数・フックを掛ける場所
//   ├─ ゲームの情報             ランク、CPU レベル、相手の表（ゲームが自分で選ぶ値）
//   ├─ 設定と状態               開始時メニューが決めた値（thPracParam）と、通しの状態（thRun）
//   ├─ 設定を当てる             その値をゲームのメモリへ書く
//   ├─ 通し中のスイッチ         無敵などのオンオフするもの（thSwitches）
//   ├─ 練習時メニューのウィンドウ
//   ├─ 練習中だけ掛けるフック
//   ├─ Backspace メニュー
//   ├─ 開始時メニュー
//   ├─ リプレイ、詳細設定のウィンドウ、トラッカー、リトライ
//   ├─ 常時掛けておくフック     中身の関数、フックの並び
//   └─ 起動時に掛けるフック
//
// ■ 処理フロー
//   処理順で追うときは最終行の TH09InitReal から上へ読む
//   C++ は使う前に定義が要るので処理よりも定義が先に書かれている
//     起動                TH09InitReal が THInitHook を掛ける
//     最初の画面          THGuiCreate がウィンドウを作り、THMainHook を掛ける
//     メニューで決定      PracticeMenuConfirm（1 回目で開始時メニューを開き、2 回目で armed を立てる）
//     ステージの前        PracticeStageSet が、難易度・ステージ・ラウンドを上書きする
//     ステージの組み立て  THGameInit が PracticeGameSet を呼び、練習中だけのフックを掛ける
//     毎フレーム          THUpdate がウィンドウの更新と、ポーズ中の R による高速リトライを司る
//     後片付け            THGameEnd がフックを外し、ウィンドウを閉じてスイッチを戻す
//                         （リトライと再戦はスイッチを残したまま「ステージの組み立て」へ戻る）
//
// ■ フックの読み方（マクロの定義は thprac_hook.h を参照）
//   ・EHOOK_DY(名前, アドレス, 命令の長さ, { 中身 })
//          ゲームがそのアドレスの命令まで来ると中身が走る
//          「命令の長さ」はバイト数で間違えるとゲームが落ちる
//          「中身」ではマクロが用意した 2 つの名前が使える
//          pCtx  そのときのレジスタ（pCtx->Eax など）であり、書き換えるとゲームに戻ったときの値が変わる
//                pCtx->Eip を書き換えると戻る先が変わるので処理を飛ばせる
//          self  そのフック自身、self->Disable() で自分を外せる
//   ・PATCH_ST(名前, アドレス, "バイト列")
//          命令そのものを書き換える、Enable / Disable で切り替える
//   ・HOOKSET_DEFINE(名前) 〜 HOOKSET_ENDDEF()
//          間に並べた EHOOK_DY などを 1 つの配列にまとめる
//          展開すると「static constinit HookCtx 名前[] = {」〜「};」になる
//          中身は { } の内側になるのでインデントしている
//   ・S(文言の名前)：画面の文言を json で設定したものからいまの言語で返す
//   ・asm_call<アドレス, 呼び方>(引数)：ゲームの関数を呼ぶ
//   ・defer(文)：いまの { } を出るときに、その文を実行する
//
// ■ 本家との違い
//   本家にあるもの:
//      練習時メニューのウィンドウ（TH09Tools）、練習中だけ掛けるフック、開始時メニュー、詳細設定のウィンドウ
//   動きが本家と違うもの:
//   - 開始時メニュー。本家は Match のマップ選択で「モード」を選ぶ欄が 1 つあるだけ
//     このバージョンは Story と Extra のキャラ選択でも開き、難易度・ステージ・ラウンド・ランク・自機の値などを選べる
//   - ランクとその上限は 1〜22、ランクが上がる間隔は 1 以上に収める（RankInRange）、本家は練習時メニューの欄に範囲が無い
//     間隔が 0 だとゲームが 0 で割り、ランクが 25 以上になるとキャラの Ex 発動のループが終わらない
//   - Match で再戦を選んでも開始時メニューの設定と Backspace メニューのスイッチが次の試合へ続く（RunState の rematch）
//     本家の再戦はマップ選択を通らないので練習時メニューが使えなくなる
//   - 長い試合のリプレイを保存すると落ちる不具合は原因から直した（th09_replay_save_estimate_fix）
//     本家の見積もりの余裕を広げるパッチ（th09_replay_save_crash_fix。0x420c92）は外した
//   本家に無いもの:
//      Backspace メニュー（THOverlay）、リプレイへの設定保存と読み込み、高速リトライ、永続 BGM、会話スキップ、トラッカー
//      仕様の単純化のため永続 BGM はリプレイの再生中も働く状態になっているが、ほかの作品の多くは再生中だけ消している
//
// 本家からの主な書き換えと、基にした規則:
//   ES.48 / ES.49   C のキャスト「(int*)x」をやめ、static_cast などの名前付きキャストにした
//   I.30            数値をアドレスとして読み替える reinterpret_cast は GameRef の 1 か所に閉じ込めた
//                   逆向き（DLL のハンドルを数値にする）は詳細設定のウィンドウに 2 か所ある
//   I.4             アドレスとそこにある値の型を 1 回だけ結び付けた（GameVar / GameTable）
//   P.1 / ES.45     「pl + 0xa8」のような生のオフセットをやめ、構造体のメンバーに名前を付けた
//   Enum.3 / Enum.5 種類を表す値は enum class にした（モード、難易度など）。大文字だけの名前はマクロ専用にした
//   C.45 / C.48     初期値はメンバーの宣言に書いた。本家の cpu_charge_p1 のような初期値の無いメンバーは置かない
//   ES.20 / ES.25   変数は使う場所で初期値と一緒に宣言し、変えないものは const にした
//   ES.3            1P 用と 2P 用に 2 回書いてあった処理を 1 つにまとめた
//   F.2 / F.3       長い関数を 1 つの仕事だけをする短い関数に分けた
//   F.20 / F.60     結果は戻り値で返す、「必ずある」引数はポインタではなく参照で受け取る
//   SL.con.1 / .2   C の配列をやめ、std::array / std::vector を使った
//   SF.22           このファイルの中だけで使うものは無名の名前空間に入れた
//   ES.31           定数や関数の代わりのマクロをやめた（本家の CHARGELOCK_BOMB など）
//   C.82 / C.128    コンストラクタから仮想関数を呼ばない / override に virtual を重ねない
//
// このファイルで決めた書き方:
//   - 引数（F.16 / F.60）:
//      必ずあるものはポインタではなく参照で受け取る
//      8 バイト以下の小さな値（int、ポインタ 2 つぶんまでの構造体）は値で渡し、それより大きいものは const の参照で渡す
//   - 条件（ES.87）:
//      bool とポインタはそのまま書き（if (player)）、整数は比べる相手を書く（if (round_life != untouched)）
//      ポインタから bool の値を作る所だけは「!= nullptr」と書く
//   - 整数の型:
//      ゲームのメモリにある値は int32_t のように幅の決まった型で持つ
//      ImGui と枠組みに渡すものは相手に合わせて int にする
//   - noexcept:
//      土台（GameRef / GameVar / GameTable）と、計算だけをする constexpr の関数に付ける
//   - 初期値（C.45）:
//      自分で作る値の構造体はメンバーに初期値を書き、ゲームのメモリに重ねる構造体（「ゲームの中の構造体」の節）には書かない
//      重ねて読み書きはするが、自分ではコピー含め作らない（C.81 本家の NON_COPYABLE で禁じている）
//   - 名前の無い領域:
//      読む必要のない領域は「gap_ + 始まる位置（16 進）」で示した
//   - 型にする値・しない値（Enum.3）:
//      難易度は enum class Difficulty にした
//      表の添字にも大小の比較にも使う値で取りうるのが 5 つだけなため。ステージとラウンドは int32_t のまま
//      ImGui の部品と JSON が int なので、型にすると境目の変換が増えるわりに、守れるものが少ない
//      代わりにラウンドの 1 始まりと 0 始まりの行き来は RoundsDone の 1 か所にまとめ、0 始まりは名前を round_done と書き分けている
//   - マクロの字下げ:
//      HOOKSET_DEFINE のように、展開すると { } を開くマクロの中身はインデントしている
//   - アドレスの置き場所:
//      ゲーム本体のアドレスは「アドレス」の節にまとめる
//      別の DLL（vpatch_th09.dll）の中の場所だけは、それを使う詳細設定のウィンドウの所に置いた
//      本家（CONTRIBUTING）はアドレスをファイルの頭の enum addrs に置くが、
//      ここでは GameVar<Player*> のように型と結び付けるので型を決める構造体の節より後ろに置く
//   - mode という名前が付くものは 3 つ、どれも別々:
//       GameMode          ゲームのモード（Story / Extra / Match）
//       cpu_dodge_mode    CPU の避け方
//       thPracParam.mode  開始時メニューを使うか。JSON のキーなので、名前を変えられない
//
// 規則どおりにできなかったところ（thprac の枠組みが決めているもの）:
//   - EHOOK_DY / PATCH_ST / HOOKSET_DEFINE / SINGLETON / GetJsonValue などのマクロ（ES.30）
//   - フックは状態を持てない関数なので状態はこのファイルの変数に置くしかない（I.2）
//   - ImGui の printf 形式の関数（ES.34）、std::format は CONTRIBUTING が禁じている
//   - THPracParam のメンバー名はそのまま JSON のキーになるので変えられない
//   - 関数名（PascalCase）と画面の部品のメンバー名（mXxx）は枠組みの名前に合わせた（NL.8）

#include "thprac_games.h"
#include "thprac_utils.h"
// 標準ヘッダは上の 2 つが読み込んでいないものだけ書く（std::vector・std::optional・std::string などは読み込まれている）
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>

namespace TH09 {
namespace {
    // ------------------------------------------------------------------------------------
    // ゲームのメモリを読み書きするための土台
    // ------------------------------------------------------------------------------------

    // 他のテンプレの基礎であり、アドレス（数値）をポインタ（アドレスを中身の型まで定義したもの）の中身に変換する操作をしている
    // 本家では *(int32_t*)0x4a7e44 というかたちで書いている
    // 型変換をここだけで行うことで安全性を高めており、参照で返すので書き換えも可能
    // ◆ 改良候補（お手本）: 本家の thprac_games.h に、同じ役目の GetMemContent / GetMemAddr がある
    // ◆   本家の作品 33 本中 21 本が GetMemContent を使うので本家の読み手はそちらの方が見慣れているが、
    // ◆   GetMemContent は値のコピーを返すので書き込みに使えない
    // ◆ 決まったこと（本家の土台）: GetMemContent / GetMemAddr の中身は C のキャスト（*(type*)addr）
    // ◆   全作品が使う土台なので全体側から直すなら花映塚のプルリクとは分ける
    // ◆   本家の側が良くないなら、避けて独自の部品を作るのではなくコメントか PR で本家に提案する
    template <typename T>
    T& GameRef(uintptr_t address) noexcept
    {
        return *reinterpret_cast<T*>(address);
    }

    // アドレスとそこにある値の型を一か所で結び付けるための型（使い分け：値が 1 個なら GameVar、複数なら GameTable）
    // アドレスに名前を付けつつ中身の型を定義したり、中身の読み書きやポインタを取ってくることができる
    // *rank は GameRef をそのまま使っているので、ポインタに必要な情報を登録しておくことで呼ぶ時何も渡さず中身を読み書きできる
    // .Ptr() は元々 GameRef でポインタの中身を返しているところを戻してポインタを取得する処理
    // (式の値の前の & はアドレスを取るもの、型の後ろにつくものが参照)
    //      定義：constexpr GameVar<int32_t> rank { 0x4a7e44 };
    //      読み書き：int32_t r = *game::rank; / *game::rank = 5;
    //      ポインタ：game::rank.Ptr()         （ImGui で使用）
    template <typename T>
    struct GameVar {
        uintptr_t address;

        T& operator*() const noexcept { return GameRef<T>(address); }
        T* Ptr() const noexcept { return &GameRef<T>(address); }
    };

    // GameVar の複数版
    // 同じ型の値が並んだ表になり、[index] を用いて index 番目を読み書きする
    // ゲームと同じく範囲をチェックしないので、添字は呼ぶ側が正しく作る
    //      定義：constexpr GameTable<CpuTimerRow> cpu_timers { 0x4a0330 };
    //      読み書き(level 番目の行)：game::cpu_timers[level]
    // (&GameRef<T>(address))[index] は &GameRef<T>(address) でポインタを返し、
    // 後ろの [index] で並んでいるデータの何番目かを指示して値を取ってくるという操作
    // 進んだ先のポインタ自身を使う機会は少ないので定義しない
    template <typename T>
    struct GameTable {
        uintptr_t address;

        T& operator[](std::ptrdiff_t index) const noexcept { return (&GameRef<T>(address))[index]; }
    };

    // 1P と 2P の配列を定義する前準備
    constexpr size_t side_count = 2;
    constexpr size_t p1 = 0;
    constexpr size_t p2 = 1;
    // std::array<T, side_count>(T が 1P/2P 用で二つ並んだ配列) に PerSide<T> って別名を付けてるよという宣言
    // Player は 2 人で固定なので使う側では省略、<T> には型名が入る
    template <typename T>
    using PerSide = std::array<T, side_count>;
    // 「for (const size_t side : both_sides)」で 1P->2P の順に回す
    constexpr PerSide<size_t> both_sides { p1, p2 };

    // 1P/2P 別で表示する用の文言を宣言、S(side_label[side]) のようにサイドで引く
    // format の 2 つはスライダーに出す書式（%d と %.3f）が入った文言
    constexpr PerSide<th_glossary_t> side_label { TH09_P1, TH09_P2 };
    constexpr PerSide<th_glossary_t> side_format_int { TH09_P1_FORMAT_INT, TH09_P2_FORMAT_INT };
    constexpr PerSide<th_glossary_t> side_format_float { TH09_P1_FORMAT_FLOAT, TH09_P2_FORMAT_FLOAT };

    // ------------------------------------------------------------------------------------
    // ゲームの中の構造体
    //
    // 構造体でくくって使うメンバーにだけ名前を付け、アドレスの隙間は Gap を使って埋める
    // 本家の「*(int32_t*)(pl + 0xa8)」を「player->round_life」にするための仕組み
    // メンバーの位置は static_assert(offsetof(…)) がビルド時に検証するため、Gap の長さを間違えるとビルドが通らないようになっている
    // Gap の名前はその隙間が始まる位置（16 進）で付けている
    //
    // どの構造体もゲームのメモリに重ねて読み書きするだけで自分では作らない（コピーではなく参照）
    // 最後の NON_COPYABLE でコピーを禁じる（& を書き忘れてコピーに書き込んでもゲームでは何も起きないが、ビルドで止める）
    // NON_COPYABLE は最後が private: で終わるので必ずメンバーの後に置くこと！
    //
    // 分け方:
    //   ゲームが別々の場所に置いている物 1 つにつき構造体 1 つ
    //   それぞれのメンバーは先頭のアドレスから決まった距離にある
    //   Player などのようにゲームが確保するたびに場所が変わるものもあるため、2 つを 1 つの構造体にはできない
    //   構造体にするのは場所が「先頭 + 距離」でしか言えない物のみ（ポインタの先にある物や表の 1 行、スタック）
    //   場所が決まっている変数は構造体にせず、「アドレス」の節でアドレスごとに GameVar にする
    // ------------------------------------------------------------------------------------

    // static_assertはビルド中の検証用ワード、なんでも示せるポインタが4バイト(32bit)かを検証して間違っていたら止める。
    // このファイルは 32 ビットのビルドにしか入らず（本家では thprac32.vcxproj）、
    // 64 ビットでビルドすれば SoundCall の offsetof の検査がビルドを止めるのでコメントアウトした
    // static_assert(sizeof(void*) == 4, "TH09 は 32 ビット。構造体の中のポインタは 4 バイトで数えている");

    // 使わない領域を埋める型、Gap<0x08> は 8 バイトぶん（std::array<std::byte, 8> の別名）
    // 標準ライブラリのarrayコンテナで、size_t型のテンプレート引数, Sizeで飛ばしたいbyteという箱を個数で指定している
    // ゲームで定義されている情報をthprac上で定義するためのこと
    // 構造体でGapを使うのはゲームと構造体のバイトの並びを揃えることで、教科書の見たい所だけ切り取った紙を上から重ねているような状態
    //（マーカーの逆）
    // 別作品ではchar(1byte)で埋めているが、こちらはstd::arrayで配列を作り、中身をbyte(1byte)として要らない分つなげて空白を作っている
    template <size_t Size>
    using Gap = std::array<std::byte, Size>;

    // ---- サイドごとの物 ----
    // CPU の避け方（内容はCPUのところを参照）
    // Player がメンバー（cpu_dodge_mode）に持つので前方宣言
    enum class DodgeMode : int32_t;

    // 自機
    // 場所: サイドごとに 1 つ
    //       試合の最初と再戦でゲームが新しく確保する（ラウンドの変わり目では作り直さない）
    //       場所が毎回変わるため、サイドのまとまりの + 0x04 にあるポインタ（game::player）かフックのレジスタからたどる
    struct Player {
        Gap<0x08> gap_00;
        // 1P = 0 / 2P = 1
        uint32_t side;
        Gap<0x70> gap_0c;
        // CPU が次に撃つチャージ攻撃、閾値は100単位
        float cpu_next_charge;
        // CPU が 2 つのモード（詰みクイック・詰み被弾）に入ってからの経過フレーム数
        // 未使用の際は -999999 になり、表（CpuTimerRow）の秒数に達すると次のモードへ移行する
        int32_t cpu_quick_timer;
        Gap<0x08> gap_84;
        int32_t cpu_take_hit_timer;
        Gap<0x08> gap_90;
        DodgeMode cpu_dodge_mode;
        Gap<0x04> gap_9c;
        int32_t card_level;
        int32_t boss_level;
        int32_t round_life;
        Gap<0x302d8> gap_ac;
        // ショットを押し続けて溜めた量
        float charge;
        // チャージゲージ
        float gauge;
        NON_COPYABLE(Player);
    };
    static_assert(offsetof(Player, side) == 0x08);
    static_assert(offsetof(Player, cpu_next_charge) == 0x7c);
    static_assert(offsetof(Player, cpu_quick_timer) == 0x80);
    static_assert(offsetof(Player, cpu_take_hit_timer) == 0x8c);
    static_assert(offsetof(Player, cpu_dodge_mode) == 0x98);
    static_assert(offsetof(Player, card_level) == 0xa0);
    static_assert(offsetof(Player, boss_level) == 0xa4);
    static_assert(offsetof(Player, round_life) == 0xa8);
    static_assert(offsetof(Player, charge) == 0x30384);
    static_assert(offsetof(Player, gauge) == 0x30388);

    // Playerがラウンド中に持ちうる値の範囲、練習時メニューや開始時メニューもここから使う
    constexpr int32_t round_life_min = 1;
    constexpr int32_t round_life_max = 10;
    // カードアタックレベルとボスアタックレベルの共通値
    constexpr int32_t level_min = 1;
    constexpr int32_t level_max = 16;
    // チャージゲージは 100 ごとに刻みがあり最大 400、CPU の次回チャージ攻撃も同じ
    constexpr int32_t charge_level_step = 100;
    constexpr int32_t charge_level_min = 1;
    constexpr int32_t charge_level_max = 4;
    // ゲージの型は float だが、最大値 400 は float でぴったり表せるので int で持つ
    // 今回のint->floatの暗黙変換は情報が欠けないので警告も出ない、一応floatで使う際はstatic_castしているがしなくてもいい
    constexpr int32_t gauge_max = charge_level_step * charge_level_max;

    // 1P のスコアまわり、命令「0x41b08a」が通しの始めに全体をリセット(=0)する
    // 場所: Player とは別でサイドのまとまりの + 0x1c にあるポインタ（game::p1_score_bundle）からたどる
    struct ScoreBundle {
        // 残機（float）
        float lives;
        // スコアは1/10で記録されている
        int32_t score;
        Gap<0x2c> gap_08;
        // 残機を 1 つ使うたびに 1 増える（float）
        float misses;
        NON_COPYABLE(ScoreBundle);
    };
    static_assert(offsetof(ScoreBundle, misses) == 0x34);
    // スコアはゲームが持っている数の10倍なのでそれを指定しておく
    constexpr int32_t score_unit = 10;

    // サイドごとの弾幕管理、現状使うのはそのサイドへ撃たれた弾の数だけ
    // 場所: サイドのまとまりの + 0x08 にあるポインタ（game::bullet_manager）からたどる
    struct BulletManager {
        Gap<0x25e164> gap_00;
        // 由来ごとと合計弾数
        uint32_t fired_by_fairy;
        uint32_t fired_by_rival;
        uint32_t fired_total;
        NON_COPYABLE(BulletManager);
    };
    static_assert(offsetof(BulletManager, fired_by_fairy) == 0x25e164);
    static_assert(offsetof(BulletManager, fired_by_rival) == 0x25e168);
    static_assert(offsetof(BulletManager, fired_total) == 0x25e16c);

    // ---- CPU ----

    // CPU のオブジェクトは Player の + 0x24 に埋め込まれている（ポインタではなく周辺にある）
    // 0x404f60 からの数行が、同じ値を 0x58(%esi) と Player + 0x7c の両方の形で読んでいる
    
    // CpuToPlayer は CPU オブジェクトのアドレスからオフセットを引いて Player を返す
    // CPUの攻撃処理の途中ではレジスタ(esi)に入っている値がCPUオブジェクトの先頭であってPlayerの先頭ではないため補正に使う
    //  使うとき：CpuToPlayer(pCtx->Esi).side
    // 要コメント
    constexpr uintptr_t cpu_object_offset = 0x24;
    Player& CpuToPlayer(uintptr_t cpu_object)
    {
        return GameRef<Player>(cpu_object - cpu_object_offset);
    }

    // CPU レベルの範囲
    constexpr int32_t cpu_level_min = 1;
    constexpr int32_t cpu_level_max = 70;

    // CPU の避け方（Player の cpu_dodge_mode で前方宣言したもの）
    // 詰みクイック(0) → 詰み被弾(1) → 棒立ち(3)の順で移る
    enum class DodgeMode : int32_t {
        quick = 0,
        take_hit = 1,
        standstill = 3,
    };

    // 残りライフから表（CpuTimerRow）の何列目を使うか決める（残機の経路はここでは見ていない）
    // タイマーと比べる秒数は残りライフで変わる、ゲームと同じように下の CpuTimerRow に 3 列ずつ入れている
    constexpr size_t round_life_column_full = 0;
    constexpr size_t round_life_column_middle = 1;
    constexpr size_t round_life_column_last = 2;
    constexpr size_t round_life_column_count = round_life_column_last + 1;
    constexpr size_t RoundLifeColumn(int32_t round_life) noexcept
    {
        if (round_life >= round_life_max)
            return round_life_column_full;
        if (round_life <= round_life_min)
            return round_life_column_last;
        return round_life_column_middle;
    }

    // CPU の表の 1 行は CPU レベルごとに 0x1c バイトで中身は秒数（int）
    // 残りライフの列ごとに前の 3 つが「詰みクイック」、次の 3 つが「詰み被弾」のタイマーと比べる値、最後に底上げダメージが入っている
    // 同じ形の行が CPU レベルの数だけ並ぶので 1 行ぶんを構造体にして GameTable で並べている
    //   そのサイドの CPU レベルの行：  const CpuTimerRow& row = game::cpu_timers[*game::cpu_level[side]];   
    //   そのライフの列の秒数：         row.quick_seconds[RoundLifeColumn(round_life)]                              
    struct CpuTimerRow {
        std::array<int32_t, round_life_column_count> quick_seconds;
        std::array<int32_t, round_life_column_count> take_hit_seconds;

        // 低レベル CPU の底上げダメージ
        // このファイルでは現状使わないが、一行の長さが分からないとインデックスから綺麗に次の行へ飛べないので置いている
        int32_t extra_damage;
        NON_COPYABLE(CpuTimerRow);
    };
    static_assert(offsetof(CpuTimerRow, take_hit_seconds) == 0x0c);
    static_assert(offsetof(CpuTimerRow, extra_damage) == 0x18);
    static_assert(sizeof(CpuTimerRow) == 0x1c);

    // 数えられていない間のタイマーの値、揺らぎはなく一定
    constexpr int32_t cpu_timer_idle = -999999;

    // ---- 試合の進み ----

    // ゲームモード
    // GameModeという型の基底型はint32_t型です（4バイトごとで並んでいます）と宣言している
    enum class GameMode : int32_t {
        story = 0,
        extra = 1,
        match = 2,
    };

    // 難易度
    // Extra は 5 つ目の難易度だが、同時に 2 つ目のモードを指す
    enum class Difficulty : int32_t {
        easy = 0,
        normal = 1,
        hard = 2,
        lunatic = 3,
        extra = 4,
    };
    constexpr int32_t difficulty_count = 5;

    // 難易度を数として使うのは下記 3 つの関数のみ
    //
    // 難易度から数への変換
    // ゲームの表の何番目で一覧の何番目か、JSON に書く値はどれもこの数を用いる
    // 使用例： const int32_t row = story_cpu_level_columns * (stage + stages_per_difficulty * DifficultyToIndex(difficulty));
    //         lunatic 9面ではstory_cpu_level_columns = 5, stages_per_difficulty = 9 なので 5*(8+9*3)=175番目が行の先頭
    //         ここから0~4のうちどれかをラウンド数や突入時残機で使い分けて読む
    constexpr int32_t DifficultyToIndex(Difficulty difficulty) noexcept
    {
        return static_cast<int32_t>(difficulty);
    }

    // 数から難易度への変換
    // ゲームが持っている数（オプション画面の値や一覧で選ばれた番号）に対して使う
    // 使用例： mDifficulty = DifficultyFromIndex(*game::menu_difficulty);
    //         *game::menu_difficulty が 3 なら lunatic と返ってくる
    //          bool型のようなもので、easy=0/normal=1/…はfalse=0/true=1とやってることは近い
    constexpr Difficulty DifficultyFromIndex(int32_t index) noexcept
    {
        return static_cast<Difficulty>(index);
    }

    // 数から難易度への変換（外からくるリプレイの JSON用 ）
    // 基本はDifficultyFromIndexと同じだが、想定外の数値を想定して 0 から 4 でなければ空（std::nullopt）を返す
    constexpr std::optional<Difficulty> ToDifficulty(int32_t value) noexcept
    {
        if (value < 0 || value >= difficulty_count)
            return std::nullopt;
        return static_cast<Difficulty>(value);
    }
    // static_assertであとから誰かが書き換えた際に変な関数の書き方をしていないかを検証している
    static_assert(ToDifficulty(4) == Difficulty::extra);
    static_assert(!ToDifficulty(5) && !ToDifficulty(-1));

    // 対戦相手の表 1 行分の定義
    // いまのステージの行の要素（キャラ）すべてに重みを付けて全要素から選出する（対戦済みの相手がいたら後ろのキャラに重みを足す）
    // 出現キャラリストは固定だが出現キャラは固定ではない
    // 同じ形の行が並ぶので、1 行ぶんを構造体にしている
    struct RivalRow {
        int16_t stage;
        Gap<0x02> gap_02;
        int16_t rival;
        Gap<0x08> gap_06;
        // Story/Extraの各面でキャラを抽選する際の重み
        // このプログラムでは使っていないが、表の全体像をわかりやすくするために宣言している
        int16_t weight;
        NON_COPYABLE(RivalRow);
    };
    static_assert(offsetof(RivalRow, rival) == 0x04);
    static_assert(offsetof(RivalRow, weight) == 0x0e);
    static_assert(sizeof(RivalRow) == 0x10);

    // ---- 画面とメニュー ----

    // メニュー画面のオブジェクト
    // マップ選択/キャラ選択のフック/リプレイの一覧はこのオブジェクト上で動く
    constexpr size_t rep_slot_count = 50; // rep_slot_size がいいのでは
    constexpr size_t rep_path_size = 0x200; // 10進数で512
    struct MainMenu {
        Gap<0x10> gap_00;
        int32_t cursor;
        Gap<0x278> gap_14;
        // リプレイのパスが入る 512 バイトのマスが 50 個
        std::array<std::array<char, rep_path_size>, rep_slot_count> rep_paths;
        Gap<0x627c> gap_668c;
        // どのリプレイスロットを選んだか
        uint32_t rep_selected;
        Gap<0x5278> gap_c90c;
        // オプション画面で選んだライフハンデ
        PerSide<int32_t> round_life;
        Gap<0x969c> gap_11b8c;
        //  Difficulty_Select(0x42a45b) | Story:2 / Extra:4 / Match:7
        //  Chara_Select | Story:3 / Extra:5(0x4254a7) / Match:8(unknown)
        //  Map_Select | Match:16(0x426334)
        int32_t screen_id;
        NON_COPYABLE(MainMenu);
    };
    static_assert(offsetof(MainMenu, cursor) == 0x10);
    static_assert(offsetof(MainMenu, rep_paths) == 0x28c);
    static_assert(offsetof(MainMenu, rep_selected) == 0xc908);
    static_assert(offsetof(MainMenu, round_life) == 0x11b84);
    static_assert(offsetof(MainMenu, screen_id) == 0x1b228);

    // screen_id の値はキャラ選択処理の 0x4254a7 中に読むため、取りうる値は 3 / 5
    // Extraの判別には5だとわかればよいので5に名前を振っている
    constexpr int32_t menu_screen_extra = 5;

    // ---- リプレイ ----

    // リプレイのヘッダ
    // 全体は 0x1ec バイトあるが、ヘッダにあるステージごとのデータのみ(stage_data)読み書きする（遊んでいないステージは 0 のまま）
    // 名前を付けたのは stage_data だけ、残りは Gap で埋めて全体の大きさを合わせている
    constexpr size_t replay_stage_slots = 10;
    struct ReplayHeader {
        Gap<0x20> gap_00;
        std::array<uint32_t, replay_stage_slots> stage_data;
        Gap<0x1a4> gap_48;
        NON_COPYABLE(ReplayHeader);
    };
    static_assert(offsetof(ReplayHeader, stage_data) == 0x20);
    static_assert(sizeof(ReplayHeader) == 0x1ec);

    // リプレイの記録・再生・保存を受け持つオブジェクト、保存する関数 0x420c60 の this
    // 構造体のメンバーで名前を付けたのは header だけ、残りは Gap で埋めて全体の大きさを合わせている
    // フックの中で edi からたどる必要があり、ReplayHeader とは別なのでポインタ（header）で指し示す
    struct ReplayManager {
        Gap<0x08> gap_00;
        ReplayHeader* header;
        Gap<0x158> gap_0c;
        NON_COPYABLE(ReplayManager);
    };
    static_assert(offsetof(ReplayManager, header) == 0x08);
    static_assert(sizeof(ReplayManager) == 0x164);

    // ---- システム ----

    // 音の管理の入口 0x43ee40 に入った時点のEspスタックをそのまま構造体にしている
    // 内部処理的には引数 3 つで ret 0xc して返ってくる
    // フックの esp からたどる
    struct SoundCall {
        uintptr_t return_address;
        int32_t bgm_cmd;
        int32_t bgm_id; // 鳴らさない時は0や別の値
        const char* bgm_name; // char 型がある番地なので 1byte ではなく 4byte
        // スタック上の引数の 1 つ上にあるもの
        // 0x42fd30 は自身用の区画を作ってスタックを使わないため、0x42fd30 から呼ばれたときはここが「0x42fd30 を呼んだ命令」への戻り先になる
        uintptr_t call_address;
        NON_COPYABLE(SoundCall);
    };
    static_assert(offsetof(SoundCall, bgm_cmd) == 0x04);
    static_assert(offsetof(SoundCall, bgm_id) == 0x08);
    static_assert(offsetof(SoundCall, bgm_name) == 0x0c);
    static_assert(offsetof(SoundCall, call_address) == 0x10);


    // ------------------------------------------------------------------------------------
    // アドレス
    // ------------------------------------------------------------------------------------

    // ゲームのデータ
    // アドレスと型を、ここで 1 回だけ結び付ける
    // ここに並ぶのは、場所が決まっている変数と表
    // グループは上の構造体の節と同じ順で、グループの中は意味の順に並べている（アドレスの順ではない）
    // 0x4a7d90 から 0x4a7ecc までは GameManager の中にある
    // 先頭から 0x38 バイトずつが 1P と 2P のまとまりで、2P のアドレスは 1P の + 0x38
    // GameManager も場所が決まった 1 つの物なので構造体にもできるが、アドレスごとに書いている
    // アドレスをそのまま書けば、資料や逆アセンブルのアドレスとそのまま突き合わせられるから
    namespace game {
        // ---- サイドごとの物 ----

        // 波かっこが 3 重なのは、外から順に「PerSide（std::array）」「その中の配列」「GameVar 1 つ」を囲んでいるから
        constexpr PerSide<GameVar<Player*>> player { { { 0x4a7d94 }, { 0x4a7dcc } } };
        // 1P のまとまりの + 0x20
        constexpr GameVar<int32_t> p1_character { 0x4a7db0 };
        constexpr GameVar<ScoreBundle*> p1_score_bundle { 0x4a7dac };
        // 各サイドのまとまりの + 0x08
        // そのサイドへ撃たれたものの数を持っている
        constexpr PerSide<GameVar<BulletManager*>> bullet_manager { { { 0x4a7d98 }, { 0x4a7dd0 } } };

        // ---- CPU ----

        // そのサイドが CPU なら、空でない
        constexpr PerSide<GameVar<void*>> cpu { { { 0x4a7db8 }, { 0x4a7df0 } } };
        constexpr PerSide<GameVar<int32_t>> cpu_level { { { 0x4a7dbc }, { 0x4a7df4 } } };
        // Story と Extra の CPU レベルの表
        // 1 行は 5 列で、ステージ 9 個 × 難易度の順に並ぶ
        // 列 0 は「残機が残っている通しが、ステージの 1 ラウンド目に使う値」で、0x415be7 が選ぶ
        // 列 1 から先を、ラウンドが 1 つずつ進む（列 1 のアドレスは 0x4a1504）
        constexpr GameTable<int32_t> story_cpu_level { 0x4a1500 };
        // Match の CPU レベルの表
        // 難易度ごとに 1 つで、4 つしかない
        constexpr GameTable<int32_t> match_cpu_level { 0x4a1884 };
        constexpr GameTable<CpuTimerRow> cpu_timers { 0x4a0330 };

        // ---- 試合の進み ----

        constexpr GameVar<GameMode> mode { 0x4a7ea8 };
        constexpr GameVar<Difficulty> difficulty { 0x4a7eac };
        constexpr GameVar<int32_t> stage { 0x4a7e8c };
        constexpr GameVar<int32_t> round { 0x4a7e90 };
        constexpr PerSide<GameVar<int32_t>> round_wins { { { 0x4a7e98 }, { 0x4a7e9c } } };
        // 使えるキャラごとに 1 つ、「誰と当たりうるか」の行の並びへのポインタ
        // 0x415ae1 が、ゲームの管理から取ったキャラ番号で引く
        // 入っているのは Story と Extra が知っている 14 人だけ
        // メルランとルナサは Match 専用で、ここには無い
        constexpr GameTable<RivalRow*> rival_rows { 0x4a14c8 };
        constexpr GameVar<int32_t> rank { 0x4a7e44 };
        constexpr GameVar<int32_t> rank_inc { 0x4a7e54 };
        constexpr GameVar<int32_t> rank_max { 0x4a7e58 };
        constexpr GameVar<int32_t> lily_timer { 0x4a7e5c };
        // ポーズ中は 0 でない
        // 0x41ac1e が GameManager + 0x13c として読み、1 と 2 のときは tick からそのまま抜ける
        // ポーズメニューは、どの出口でもここへ 0 を書く
        constexpr GameVar<uint8_t> pause_state { 0x4a7ecc };
        // ゲーム場面をどう抜けたか
        // 読まれるのは 2 回で、同時には読まれない
        // 入口の 0x41b775 は「新しい通しか」を、片づけの 0x41b856 は「通しが終わってリプレイを残す価値があるか」をここから読む
        constexpr GameVar<int32_t> scene_left_by { 0x4b3690 };

        // ---- 画面とメニュー ----

        // メニュー画面のオブジェクト
        // 0x42ab4c がここへ入れる
        constexpr GameVar<MainMenu*> main_menu { 0x4ac8c0 };
        constexpr GameVar<uint8_t> menu_difficulty { 0x4b3538 };
        // キャラ選択のカーソルが、どのキャラを指しているか
        // 0x4255ab が読む
        constexpr GameTable<uint8_t> char_ids { 0x4a1d7c };
        // オプション画面が持っている最初の残機
        // 同じまとまりの中で、難易度の 4 バイト手前にある
        // Story の初期化は 0x41b0ab でこれを読むが、読むのは「0x41b042 が確保して 0x4b3488 から 204 バイトをコピーしたもの」の方
        // だから 0x4b3534 は、その初期化が言う 0xac に当たる
        constexpr GameVar<uint8_t> menu_lives { 0x4b3534 };

        // ---- システム ----

        // ゲームが、読むパスすべての前に付ける文字列の先頭
        // 起動時に 0x42e3b0 が「exe のあるフォルダと区切り文字」を入れる
        // 取得に失敗したときは "./" になる
        // 前に付ける処理は 0x42adc0
        constexpr GameVar<char> exe_dir { 0x4acd08 };
        // GameGuiInit に渡す 4 つ
        // 引数の型が int なので、int で持つ
        constexpr int hwnd = 0x4b30b0;
        constexpr int d3d_device = 0x4b3108;
        constexpr int input_reg1 = 0x4acf3a;
        constexpr int input_reg2 = 0x4acf38;
        // 音を出すものは、すべてこのオブジェクトを通る
        // 再開の 0x423498 は自分ではこれを取ってこないので、ポーズメニューが 0x434af7 で渡している
        constexpr uintptr_t sound_manager = 0x4dc698;
    }

    // scene_left_by が取る値のうち、ここで書くのは 2 だけ
    // ステージが終わると 3 が残り、入口はそれを「続き」と読む
    // メニューで決定すると 2 が残り、入口はそれを「最初から」と読む
    constexpr int32_t scene_left_confirm = 2;
    // 「再戦」の項目を選ぶと、10 が残る（書くのは 0x434dc1）
    constexpr int32_t scene_left_rematch = 10;

    // ゲームの関数の入口のアドレス
    // 呼ぶときは、すぐ下の PlayDecideSound などを通す
    namespace func {
        // 0x4313bd がステージを出るときに呼ぶもの
        // 2 つのカウンタを範囲に収め、0x4b36b8 に 1 を入れ、ゲーム場面の 2 つのノードを自分で登録から外す
        // 引数なし
        constexpr uintptr_t scene_leave = 0x41a827;
        // 0x4313bd がする残り半分
        // 場面の 2 つのノードを登録し直し、その中から 0x42b1e0 が「入る」処理を走らせる
        // 引数も this も無い
        constexpr uintptr_t scene_build = 0x41b9d0;
        // ポーズに答える「7」
        // 引数 3 つは、この関数が自分で積む
        // sound_manager の thiscall
        constexpr uintptr_t sound_resume = 0x423498;
        // メニューの音を、番号で鳴らす
        // stdcall で引数 2 つ
        // 番号を 0x4dc698 の sound_manager に積んで、その待ち行列を回す
        constexpr uintptr_t play_se = 0x422f17;
        // ライフを削り切られたサイドに対して、ゲームが呼ぶもの
        // 自機の thiscall で引数なし
        constexpr uintptr_t player_die = 0x41e420;
    }

    // マップ選択とキャラ選択の決定が、画面を次へ渡す前に鳴らす音
    // 開始時メニューのフックは決定の処理のこの半分を肩代わりする
    // どちらの決定も同じ番号を頼む
    constexpr int32_t se_decide = 0x0a;

    void PlayDecideSound()
    {
        asm_call<func::play_se, Stdcall>(se_decide, 0);
    }
    void KillPlayer(Player& player)
    {
        asm_call<func::player_die, Thiscall>(&player);
    }
    void ResumeSound()
    {
        asm_call<func::sound_resume, Thiscall>(game::sound_manager);
    }
    void LeaveScene()
    {
        asm_call<func::scene_leave, Cdecl>();
    }
    void BuildScene()
    {
        asm_call<func::scene_build, Cdecl>();
    }

    // フックを掛ける場所（命令のアドレス）と、そこから飛ばす先
    // 同じ名前に _skip などが付いたものが、そのフックの飛ばす先
    namespace site {
        // ---- パッチ ----
        constexpr uintptr_t rank_lock = 0x41ac7f;
        constexpr uintptr_t disable_map_select = 0x424671;
        // 0x4254c8 の jne を無条件のジャンプに変えると、キャラが決まった後にゲーム自身が通る分岐へ入る
        // カーソルも、Shift で届くライフの調整（0x4254ce）も止まる
        // 決定とキャンセルのキーの判定は生きたまま
        constexpr uintptr_t disable_char_select = 0x4254c8;
        constexpr uintptr_t disable_mutex = 0x42d928;
        // 保存の関数 0x420c60 の中
        // 書き出しに要る大きさを見積もるループ（0x420ca0）の直前の「mov $0x101ec,%ecx」（5 バイト）
        // ここへ途中から飛び込む分岐は無い
        constexpr uintptr_t replay_save_estimate = 0x420c8f;

        // ---- 練習中だけ掛けるフック ----
        constexpr uintptr_t invincible = 0x41e8ec;
        constexpr uintptr_t invincible_skip = 0x41e8f1;
        constexpr uintptr_t infinite_round_life = 0x41e5f9;
        constexpr uintptr_t infinite_round_life_skip = 0x41e63c;
        constexpr uintptr_t cpu_attack_lock = 0x404f80;
        constexpr uintptr_t cpu_attack_lock_skip = 0x404fe1;
        constexpr uintptr_t o_lily = 0x41ad6c;
        constexpr uintptr_t o_lily_skip = 0x41ae30;
        constexpr uintptr_t o_fairy = 0x40fd14;
        constexpr uintptr_t o_fairy_skip = 0x40ff4d;
        constexpr uintptr_t o_pellets_random = 0x41d540;
        constexpr uintptr_t o_pellets_random_skip = 0x41d6dd;
        constexpr uintptr_t o_pellets_rival = 0x41e1a6;
        constexpr uintptr_t o_pellets_rival_skip = 0x41e2c5;
        constexpr uintptr_t o_large_bullets = 0x41dd13;
        constexpr uintptr_t o_large_bullets_skip = 0x41dea6;
        constexpr uintptr_t o_spirits_random = 0x41d3aa;
        constexpr uintptr_t o_spirits_random_skip = 0x41d526;
        constexpr uintptr_t o_spirits_rival = 0x4105da;
        constexpr uintptr_t o_spirits_rival_skip = 0x41071d;
        constexpr uintptr_t o_ex = 0x41d389;
        constexpr uintptr_t o_ex_skip = 0x41d38c;
        // この 3 つは関数の入口
        // 出さないときは、入ってすぐ戻る
        constexpr uintptr_t o_lv2 = 0x441350;
        constexpr uintptr_t o_lv3 = 0x4413d0;
        constexpr uintptr_t o_boss = 0x441420;
        constexpr uintptr_t unpause = 0x434ad8;
        // 溜め量とゲージの 2 つを続けて書き換えている 8 か所
        constexpr std::array<uintptr_t, 8> charge_write {
            0x41ca86, 0x41cb39, 0x41cab9, 0x41cafa,
            0x41e563, 0x41e4e3, 0x41e51c, 0x41e5ac,
        };
        // ゲージを減らす関数 2 つの入口
        constexpr std::array<uintptr_t, 2> charge_spend { 0x41f310, 0x41bc90 };

        // ---- 常時掛けておくフック ----
        constexpr uintptr_t map_confirm = 0x4263d5;
        constexpr uintptr_t map_select_cancel = 0x426507;
        // マップ選択の処理で、3 つの frame カウンタを過ぎて 1 を返すところ
        constexpr uintptr_t map_select_leave = 0x4266ad;
        constexpr uintptr_t prac_stage = 0x4264a7;
        constexpr uintptr_t char_confirm = 0x4255c0;
        constexpr uintptr_t char_select_cancel = 0x4257bd;
        // キャラ選択の処理での、map_select_leave に当たるところ
        // キャンセルの 0x4257fa も自分でここへ飛ぶ
        constexpr uintptr_t char_select_leave = 0x425ac4;
        constexpr uintptr_t prac_stage_charsel = 0x425789;
        constexpr uintptr_t rep_menu_enter = 0x426bd8;
        constexpr uintptr_t rep_menu_select = 0x426b80;
        constexpr uintptr_t rep_menu_start = 0x42696f;
        constexpr uintptr_t rep_missing_stage = 0x4208e6;
        constexpr uintptr_t rep_missing_stage_next = 0x4208e0;
        constexpr uintptr_t rep_missing_stage_done = 0x4208f7;
        constexpr uintptr_t save_replay = 0x421124;
        constexpr uintptr_t update = 0x42c7b5;
        constexpr uintptr_t render = 0x42dd51;
        constexpr uintptr_t dialogue_due_1 = 0x416602;
        constexpr uintptr_t dialogue_due_2 = 0x416ee2;
        constexpr uintptr_t dialogue_skip_1 = 0x4165c6;
        constexpr uintptr_t dialogue_skip_1_to = 0x4165da;
        constexpr uintptr_t dialogue_skip_2 = 0x416ce8;
        constexpr uintptr_t dialogue_skip_2_to = 0x416ec1;
        constexpr uintptr_t dialogue_skip_3 = 0x416fcd;
        constexpr uintptr_t dialogue_skip_3_to = 0x416fe1;
        constexpr uintptr_t dialogue_skip_4 = 0x417014;
        constexpr uintptr_t dialogue_skip_4_to = 0x417028;
        constexpr uintptr_t prac_rival = 0x415b84;
        constexpr uintptr_t msg_stage_intro = 0x418236;
        constexpr uintptr_t msg_round_result_1 = 0x417aec;
        constexpr uintptr_t msg_round_result_2 = 0x417b05;
        constexpr uintptr_t msg_round_result_3 = 0x417b2d;
        constexpr uintptr_t sound_entry = 0x43ee40;
        constexpr uintptr_t game_end = 0x41b82a;
        constexpr uintptr_t game_init = 0x41b5c5;
        constexpr uintptr_t gui_reinit = 0x42e50f;
        constexpr uintptr_t dpad = 0x42b823;

        // ---- 起動時に掛けるフック ----
        constexpr uintptr_t gui_init_1 = 0x42a0c4;
        constexpr uintptr_t gui_init_2 = 0x42e627;
    }

    // 溜め量とゲージを続けて書き換える 2 命令（6 バイト + 6 バイト）の長さ
    // 0x41ca86 と 0x41e563 の 2 か所で、「mov reg,0x30384(%esi)」「mov reg,0x30388(%esi)」が並んでいるのを検証してある
    constexpr DWORD charge_write_length = 12;

    // 保存の関数 0x420c60 が、リプレイのパスを置いておくフレームの場所（ebp - 0x20）
    // 0x420c6e が 1 回だけそこへ入れ、読み戻すのは 0x421098 だけ
    // その間、ebp は動かない
    constexpr uintptr_t save_replay_path_slot = 0x20;
    // 同じ関数が、ヘッダのコピーを置くフレームの場所（ebp - 0x218 から 0x1ec バイト）
    // コピーするのは 0x420ceb
    constexpr uintptr_t save_replay_header_slot = 0x218;
    // 音の入口 0x43ee40 が、戻るときに自分で片づける引数のバイト数（ret 0xc）
    // SoundCall の引数 3 つぶんと同じ
    constexpr DWORD sound_entry_stack_args = 0x0c;
    static_assert(offsetof(SoundCall, call_address) - offsetof(SoundCall, bgm_cmd) == sound_entry_stack_args);

    // 音の管理のただ 1 つの入口（site::sound_entry）が、どこへ戻るか
    // 戻り先を見れば、ゲームのどこが音を頼んだのかが分かる
    // 永続 BGM が見分ける頼み 1 種類ごとに 1 つある
    // 0x4319e5 と 0x4319f7 は 0x431930 の中の「止める」と「鳴らす」、0x42fd70 と 0x42fd7a は 0x42fd30 の中の 2 つ、0x41ab9e と 0x4234a6 はポーズと再開
    namespace bgm_return {
        constexpr uintptr_t stop_swap = 0x4319e5;
        constexpr uintptr_t play = 0x4319f7;
        constexpr uintptr_t stop_keep = 0x42fd70;
        constexpr uintptr_t stop = 0x42fd7a;
        constexpr uintptr_t pause = 0x41ab9e;
        // 再開の 0x4234a6 は、わざと扱わない（IsHeldBgmRequest の default）
        // メッセージの命令 7 番を負のキーで呼んだもの
        // その switch が持つ、ただ 1 つの「止める」
        constexpr uintptr_t stop_from_script = 0x416da9;
    }

    // フックの中から、いま入った関数をすぐ戻らせる
    // stack_args は、その関数が自分で片づける引数のバイト数（「ret 4」なら 4）
    void ReturnFromFunction(CONTEXT& context, DWORD stack_args = 0)
    {
        context.Eip = PopHelper(&context);
        context.Esp += stack_args;
    }

    // ------------------------------------------------------------------------------------
    // ゲームの情報
    //
    // ゲームが自分で選ぶ値を、同じ計算で出す
    // ここにあるものは、開始時メニューの設定（thPracParam）も通しの状態（thRun）も読まない
    // ------------------------------------------------------------------------------------

    // ---- キャラ ----

    // キャラ
    // ゲームが番号を振っている順
    // 6 人は共有の用語集にもう名前があるので、足したのは残りだけ
    constexpr std::array<th_glossary_t, 16> character_names {
        TH_TRACKER_REIMU, TH_TRACKER_MARISA, TH_TRACKER_SAKUYA, TH_TRACKER_YOUMU,
        TH09_REISEN, TH_TRACKER_CIRNO, TH09_LYRICA, TH09_MYSTIA,
        TH09_TEWI, TH09_YUUKA, TH_TRACKER_AYA, TH09_MEDICINE,
        TH09_KOMACHI, TH09_EIKI, TH09_MERLIN, TH09_LUNASA,
    };
    constexpr bool IsCharacter(int32_t id) noexcept
    {
        return id >= 0 && std::cmp_less(id, character_names.size());
    }
    // IsCharacter(id) が真のときだけ呼ぶこと
    constexpr th_glossary_t CharacterName(int32_t id) noexcept
    {
        return character_names[static_cast<size_t>(id)];
    }

    // ---- このツールが許す範囲 ----

    // ランクと、その上限に入れてよい範囲
    // 22 は、ゲーム自身が書くいちばん大きい上限
    // これより大きくすると、キャラごとの Ex 発動の「払える間くり返す」ループで、1 回に払う量が 0 以下になって終わらなくなる（いちばん早いのは文の 0x449780 で、ランク 25）
    constexpr int32_t rank_floor = 1;
    constexpr int32_t rank_ceiling = 22;
    // ランクが上がる間隔（フレーム数）の下限
    // 0 だと、0x41ac7a の div が 0 で割ってしまう
    constexpr int32_t rank_inc_floor = 1;

    // 値を、上の範囲に収めたものを返す
    // ランクにも、その上限にも使う
    // ゲームのメモリへ書く値は、開始時メニューから来たものも、リプレイの JSON から来たものも、練習時メニューの欄に打ち込まれたものも、これを通す
    constexpr int32_t RankInRange(int32_t rank) noexcept
    {
        return std::clamp(rank, rank_floor, rank_ceiling);
    }
    constexpr int32_t RankIncInRange(int32_t rank_inc) noexcept
    {
        return std::max(rank_inc, rank_inc_floor);
    }
    // 範囲の外の値を入れて、収まることを検証する
    // コンパイルのときに検査される
    static_assert(RankInRange(99) == 22 && RankInRange(25) == 22 && RankInRange(0) == 1);
    static_assert(RankInRange(1) == 1 && RankInRange(22) == 22);
    static_assert(RankIncInRange(0) == 1 && RankIncInRange(-5) == 1 && RankIncInRange(600) == 600);

    // ---- ラウンド・ランク・CPU レベル・相手 ----

    // ラウンドは、画面と JSON では 1 始まり、ゲームのメモリでは 0 始まり
    // 0 始まりの方は「済んだラウンドの数」でもあるので、このファイルでは round_done と呼ぶ
    constexpr int32_t RoundsDone(int32_t round) noexcept
    {
        return round - 1;
    }

    struct RankValues {
        int32_t rank = 0;
        int32_t rank_max = 0;
        int32_t rank_inc = 0;
        int32_t card_lv = 0;
    };

    // Match の初期化（0x41b2ee）が自分で選ぶ値
    constexpr RankValues MatchRank(Difficulty difficulty) noexcept
    {
        switch (difficulty) {
        case Difficulty::easy:
            return { .rank = 1, .rank_max = 16, .rank_inc = 1800, .card_lv = 1 };
        case Difficulty::normal:
            return { .rank = 1, .rank_max = 20, .rank_inc = 900, .card_lv = 1 };
        case Difficulty::hard:
            return { .rank = 6, .rank_max = 22, .rank_inc = 720, .card_lv = 4 };
        case Difficulty::lunatic:
        case Difficulty::extra:
            break;
        }
        // Lunatic の値
        // それより上の難易度にも、5 つのどれでもない値にも、これを返す
        return { .rank = 8, .rank_max = 22, .rank_inc = 900, .card_lv = 8 };
    }

    // Story と Extra の、ラウンドの始めの値
    // ラウンドが進んだ分のランクは、まだ引いていない（引くのは下の StoryRank）
    // stage は 0 始まり
    // rank_inc（ランクが上がる間隔）は、ラウンドの切り替え（0x41b647）の式から取った
    // ただし 1 ラウンド目の間隔は、その式に round_done == 0 を入れた値ではない
    // Lunatic の 1 ラウンド目は 720 だが、式どおりなら 900 になる
    constexpr RankValues StoryRankBase(int32_t stage, Difficulty difficulty, int32_t round_done) noexcept
    {
        const bool first_round = round_done == 0;
        switch (difficulty) {
        case Difficulty::easy:
            return {
                .rank = stage / 3 + 1,
                .rank_max = stage / 2 + 6,
                .rank_inc = first_round ? 1800 : (round_done + 3) * 600,
                .card_lv = 1,
            };
        case Difficulty::normal:
            return {
                .rank = stage + 1,
                .rank_max = stage + 10,
                .rank_inc = first_round ? 1200 : (round_done + 2) * 600,
                .card_lv = 1,
            };
        case Difficulty::hard:
            return {
                .rank = stage + 3,
                .rank_max = stage / 2 + 15,
                .rank_inc = first_round ? 900 : round_done * 600 + 900,
                .card_lv = 4,
            };
        case Difficulty::lunatic:
            return {
                .rank = stage + 6,
                .rank_max = stage / 2 + 17,
                .rank_inc = first_round ? 720 : round_done * 600 + 900,
                .card_lv = 8,
            };
        case Difficulty::extra:
            break;
        }
        // Extra の値
        // 5 つのどれでもない値にも、これを返す
        return {
            .rank = 18,
            .rank_max = 22,
            .rank_inc = first_round ? 600 : (round_done + 1) * 600,
            .card_lv = 10,
        };
    }

    // ラウンドが 1 つ進むたびに、ランクはこれだけ下がる
    // rank_floor より下にはならない
    constexpr int32_t rank_drop_per_round = 2;

    // Story と Extra の値
    constexpr RankValues StoryRank(int32_t stage, Difficulty difficulty, int32_t round_done) noexcept
    {
        RankValues r = StoryRankBase(stage, difficulty, round_done);
        r.rank = std::max(r.rank - rank_drop_per_round * round_done, rank_floor);
        return r;
    }

    // 書き写し間違いに気付けるように、値のいくつかをコンパイルのときに検証する
    static_assert(MatchRank(Difficulty::hard).rank_max == 22);
    static_assert(MatchRank(Difficulty::extra).rank == MatchRank(Difficulty::lunatic).rank);
    static_assert(StoryRank(0, Difficulty::easy, 0).rank == 1);
    static_assert(StoryRank(8, Difficulty::easy, 0).rank_max == 10);
    static_assert(StoryRank(0, Difficulty::lunatic, 0).rank_inc == 720);
    static_assert(StoryRank(0, Difficulty::lunatic, 1).rank_inc == 1500);
    static_assert(StoryRank(0, Difficulty::normal, 3).rank == rank_floor);

    // ゲームが自分で選ぶ値を再現する
    constexpr RankValues CalcRank(GameMode mode, int32_t stage, Difficulty difficulty, int32_t round_done) noexcept
    {
        if (mode == GameMode::match)
            return MatchRank(difficulty);
        return StoryRank(stage, difficulty, round_done);
    }

    // Story と Extra で、相手の CPU レベルを表から引く
    // ゲームと同じく範囲をチェックしないので、行の終わりを越えたラウンドは次のステージの行に入る
    constexpr int32_t story_cpu_level_columns = 5;
    constexpr int32_t stages_per_difficulty = 9;
    int32_t StoryCpuLevel(int32_t stage, Difficulty difficulty, int32_t round_done, bool has_lives)
    {
        const int32_t row = story_cpu_level_columns
            * (stage + stages_per_difficulty * DifficultyToIndex(difficulty));
        // 1 ラウンド目だけは表を進めない
        // 残機が残っていれば列 0（0x415be7）、残っていなければ列 1（0x415c1e）
        // 2 ラウンド目からは、ラウンドの切り替え 0x417be4 が列 1 から数えて読む
        const int32_t column = (round_done == 0 && has_lives) ? 0 : 1 + round_done;
        return game::story_cpu_level[row + column];
    }

    // そのステージで当たりうる相手を、ゲームが抽選で歩くのと同じ順に並べて返す
    // 表の終わりは、ステージが負の行
    // 相手が -1 の行（「相手なし」）は飛ばす
    std::vector<int32_t> RivalsAt(int32_t character, int32_t stage)
    {
        std::vector<int32_t> rivals;
        if (!IsCharacter(character))
            return rivals;
        for (const RivalRow* row = game::rival_rows[character]; row->stage >= 0; ++row) {
            if (row->stage == stage && row->rival >= 0)
                rivals.push_back(row->rival);
        }
        return rivals;
    }

    // そのステージで当たりうる相手のうち、wanted が何番目か
    // いなければ空
    std::optional<uint32_t> RivalPickIndex(int32_t character, int32_t stage, int32_t wanted)
    {
        const std::vector<int32_t> rivals = RivalsAt(character, stage);
        const auto found = std::find(rivals.begin(), rivals.end(), wanted);
        if (found == rivals.end())
            return std::nullopt;
        return static_cast<uint32_t>(found - rivals.begin());
    }


    // ------------------------------------------------------------------------------------
    // 設定と状態
    //
    // 開始時メニューが決めた値（thPracParam）と、通しをまたいで覚えておく状態（thRun）
    // ------------------------------------------------------------------------------------

    // メニューが触らなかった項目の印は 2 種類ある
    //   absent（-1）    難易度・相手・残機・ゲージに使う
    //                   この 4 つは 0 を正しい値として選べるので、0 を印にできない
    //                   残機がこの仲間に入るのは Extra のせいで、Extra は残機 0 で始まる
    //   untouched（0）  ほかの項目に使う
    //                   下限が 1 なので、0 がそのまま印になる
    //                   得点とリリーのタイマーだけは下限が 0 だが、ゲームもこの 2 つを 0 から始めるので、
    //                   0 を選んでも「触っていない」と同じ結果になる
    constexpr int32_t absent = -1;
    constexpr int32_t untouched = 0;
    // absent を印にする項目に、値が入っているか
    // リプレイの JSON から来た負の値は、どれも「入っていない」として扱う
    constexpr bool IsPresent(int32_t value) noexcept
    {
        return value > absent;
    }
    // thPracParam.mode の値
    // 0 は「開始時メニューを使わない」で、一覧の 1 番目
    constexpr int32_t practice_off = 0;

    // THPracParam のうち、1P と 2P で同じ形をしている部分
    struct SideParam {
        int32_t round_life = untouched;
        int32_t gauge = absent;
        int32_t card_lv = untouched;
        int32_t boss_lv = untouched;
        int32_t cpu_lv = untouched;
    };

    struct THPracParam {
        int32_t mode = practice_off;
        int32_t difficulty = absent;
        int32_t rival = absent;
        int32_t stage = 0;
        int32_t round = 0;
        int32_t life = absent;
        int32_t hp_p1 = untouched;
        int32_t hp_p2 = untouched;
        int32_t gauge_p1 = absent;
        int32_t gauge_p2 = absent;
        int32_t card_lv_p1 = untouched;
        int32_t card_lv_p2 = untouched;
        int32_t boss_lv_p1 = untouched;
        int32_t boss_lv_p2 = untouched;
        int32_t rank = 0;
        int32_t rank_max = untouched;
        int32_t rank_inc = untouched;
        int32_t cpu_lv_p1 = untouched;
        int32_t cpu_lv_p2 = untouched;
        int32_t lily = untouched;
        int64_t score = untouched;

        // 初期値は上の宣言に書いてあるので、作り直すだけで全部が初期値に戻る
        void Reset()
        {
            *this = THPracParam {};
        }
        // 開始時メニューを使う通しか
        bool IsPractice() const
        {
            return mode != practice_off;
        }
        SideParam Side(size_t side) const
        {
            if (side == p1)
                return { hp_p1, gauge_p1, card_lv_p1, boss_lv_p1, cpu_lv_p1 };
            return { hp_p2, gauge_p2, card_lv_p2, boss_lv_p2, cpu_lv_p2 };
        }
        // 引数が const でないのは、ParseJson マクロが json.data() を書き込める形で使うため
        bool ReadJson(std::string& json)
        {
            // ParseJson は最初に Reset() を呼ぶ
            ParseJson();

            ForceJsonValue(game, "th09");
            GetJsonValue(mode);
            GetJsonValue(difficulty);
            GetJsonValue(rival);
            GetJsonValue(stage);
            GetJsonValue(round);
            GetJsonValue(life);
            GetJsonValue(hp_p1);
            GetJsonValue(hp_p2);
            GetJsonValue(gauge_p1);
            GetJsonValue(gauge_p2);
            GetJsonValue(card_lv_p1);
            GetJsonValue(card_lv_p2);
            GetJsonValue(boss_lv_p1);
            GetJsonValue(boss_lv_p2);
            GetJsonValue(rank);
            GetJsonValue(rank_max);
            GetJsonValue(rank_inc);
            GetJsonValue(cpu_lv_p1);
            GetJsonValue(cpu_lv_p2);
            GetJsonValue(lily);
            GetJsonValue(score);
            return true;
        }
        std::string GetJson() const
        {
            CreateJson();

            AddJsonVersion();
            AddJsonValueEx(game, "th09");
            AddJsonValue(mode);
            AddJsonValue(stage);
            AddJsonValue(round);
            AddJsonValue(rank);
            // 触らなかった項目は、キーごと書かない
            // 難易度: Extra だけは選ぶ余地が無いので、Extra では書かれない
            if (IsPresent(difficulty))
                AddJsonValue(difficulty);
            // 相手: 書かれていなければ、抽選をゲームに任せたということ
            if (IsPresent(rival))
                AddJsonValue(rival);
            if (IsPresent(life))
                AddJsonValue(life);
            if (hp_p1 != untouched)
                AddJsonValue(hp_p1);
            if (hp_p2 != untouched)
                AddJsonValue(hp_p2);
            if (IsPresent(gauge_p1))
                AddJsonValue(gauge_p1);
            if (IsPresent(gauge_p2))
                AddJsonValue(gauge_p2);
            if (card_lv_p1 != untouched)
                AddJsonValue(card_lv_p1);
            if (card_lv_p2 != untouched)
                AddJsonValue(card_lv_p2);
            if (boss_lv_p1 != untouched)
                AddJsonValue(boss_lv_p1);
            if (boss_lv_p2 != untouched)
                AddJsonValue(boss_lv_p2);
            if (rank_max != untouched)
                AddJsonValue(rank_max);
            if (rank_inc != untouched)
                AddJsonValue(rank_inc);
            if (cpu_lv_p1 != untouched)
                AddJsonValue(cpu_lv_p1);
            if (cpu_lv_p2 != untouched)
                AddJsonValue(cpu_lv_p2);
            if (lily != untouched)
                AddJsonValue(lily);
            if (score != untouched)
                AddJsonValue(score);

            ReturnJson();
        }
    };
    THPracParam thPracParam {};

    // 通しをまたいで覚えておく状態
    // フックは状態を持てないので、ここに置く
    //
    // 誰が書くか（読む所は、メンバーの名前で検索すれば出てくる）:
    //   armed            立てる: PracticeMenuConfirm の 2 回目、THGuiRep の「再生を始めた」、PracticeRetry
    //                    下ろす: THGameInit
    //   practice         立てる: THGameInit              下ろす: THGameEnd
    //   retrying         立てる: PracticeRetry の始め    下ろす: PracticeRetry の終わり
    //   rematch          決める: THGameEnd               下ろす: THGameInit
    //   stage_intro      立てる: th09_msg_stage_intro    下ろす: th09_msg_round_result_1 から 3
    //   pause_skipped    決める: RecordPauseSkipped（ポーズのたびに決め直す）
    //   tools_allowed    決める: THGameInit              下ろす: THGameEnd
    //   overlay_allowed  立てる: THGameInit              下ろす: THGameEnd
    //
    // THGameEnd の後片付けが戻さないものが 4 つある
    // armed は、次の THGameInit が使い切るためのもの
    // retrying は、PracticeRetry の中で立って下りる
    // stage_intro と pause_skipped は、次の会話と次のポーズが必ず書き直す
    struct RunState {
        // 開始時メニューで決定した（またはパラメータ付きのリプレイを始めた）ので、次のゲームの初期化で thPracParam を当てる
        // 初期化が使い切って false に戻すので、その次の普通の通しやタイトルのデモには響かない
        bool armed = false;
        // 開始時メニューから出た通しが組み立てられてから、ゲーム場面が片づけられるまで true
        // thPracParam.mode は通しより長く残るので、これが無いと会話スキップがタイトルのデモや次の普通の通しにも掛かってしまう
        bool practice = false;
        // リトライの間だけ true
        // リトライは場面を畳んでもう一度組み立てる
        // 片づけは通しが持っていたものを全部消すが、それは通しが終わるときに正しく、リトライでは間違い
        // リトライは同じ通しを、永続 BGM も含めて、そのまま返すものだから
        bool retrying = false;
        // Match の「再戦」で場面が片づけられてから、次の初期化までの間だけ true
        // 再戦はマップ選択を通らないので、armed が立たない
        // これが無いと、再戦した試合には設定が当たらず、練習の機能も戻ってこない
        bool rematch = false;
        // メッセージの仕組みが、いまどの会話を流しているか
        // 飛ばすのはステージの始まりの会話だけ
        // ラウンドが決まったときの台詞は見る価値があるので、そのままにする
        // 前者を始めるのは 0x418236、後者は 0x417aec / 0x417b05 / 0x417b2d
        bool stage_intro = false;
        // いまのポーズを、永続 BGM が「飛ばした」かどうか
        // リトライはポーズメニューから正規の出口を通らずに出るので、ポーズへの返事を自分でする必要がある
        // 飛ばされたポーズに返事をすると、再開するものが無いのに再開を頼むことになる
        bool pause_skipped = false;
        // 練習時メニューのウィンドウを開けてよいか
        // Match の初期化のたびに決め直すので、自分の通しより長くは残らない
        bool tools_allowed = false;
        // Backspace メニューを開けてよいか
        bool overlay_allowed = false;
    };
    RunState thRun;

    // 開始時メニューの設定を、これから組み立てられる通しに当てるか
    bool ShouldApplyParam()
    {
        return thRun.armed && thPracParam.IsPractice();
    }

    // ------------------------------------------------------------------------------------
    // 設定を当てる
    //
    // 設定（引数の param）を、ゲームのメモリへ書く
    // 書く時機は 2 回ある
    // ステージの前の PracticeStageSet と、ステージの組み立ての最後の PracticeGameSet
    // ------------------------------------------------------------------------------------

    // 難易度が保存された直後、対戦が組み立てられる前に走る
    // ステージはこの早さで書く必要がある
    // CPU が、対戦を組み立てる間にステージを自分の状態へコピーするから
    // ラウンドは PracticeGameSet でもう一度書く
    // 残るのはそちらの値で、ここで書いた分は 0x41afb4 が 0 にする
    // この 2 つの間でラウンドを読む者は見つからなかったが、「見つからない」と「いない」は同じではないので、ここでも書いておく
    void PracticeStageSet(const THPracParam& param)
    {
        // これを呼ぶ 2 か所は、どちらも「ゲームがオプション画面の難易度を 0x4a7eac へコピーした」直後にある（キャラ選択は 0x425784、マップ選択は 0x4264a2）
        // オプション画面の側のコピーは、次にメニューを通るまで誰も読み直さない
        // だから書くのはここだけで足りる
        // 設定のまとまり自体には触らない
        //
        // メニューが触らなかったとき（absent）と、リプレイの JSON に 0 から 4 でない数が入っていたときは、空が返るので書かない
        const std::optional<Difficulty> difficulty = ToDifficulty(param.difficulty);
        if (difficulty) {
            *game::difficulty = *difficulty;
            // Extra は難易度であると同時にモードでもある
            // 残機 1・満タンのゲージ・50 万点ごとのエクステンド・コンティニュー不可・被弾後の長い無敵は、モードの側が配っている
            // 0x41ea6d のタイマーが尋ねる 0x404970 は 0x4a7ea8 だけを読むので、Story のメニューから Extra を頼むならモードも動かさないと、名前だけの Extra になる
            // Story のキャラ選択がモードを書くのは 0x425758 と 0x42576b で、どちらもここより前
            if (*difficulty == Difficulty::extra && *game::mode == GameMode::story)
                *game::mode = GameMode::extra;
        }
        if (*game::mode != GameMode::match)
            *game::stage = param.stage;
        *game::round = RoundsDone(param.round);
    }

    // Match の初期化は 0x41afb4 でラウンドのカウンタを 0 にするので、もう一度書く
    //
    // 自機の横の花は、この 2 つの勝ち数からそのまま描かれる
    // 0x41afc0 がラウンドのカウンタと一緒に 0 にする
    // ゲームは「2 つの合計 = ラウンドのカウンタ」を保っているので、ゲームがしたはずの配り方で配る
    // Story と Extra のステージは 1 本取れば勝ちなので、済んだラウンドはすべて相手のもの
    // Match は 2 本先取なので、3 ラウンド目に立てるのは 1-1 のときだけ
    void WriteRoundCounters(GameMode mode, int32_t round_done)
    {
        *game::round = round_done;
        if (mode == GameMode::match) {
            // 済んだラウンドが 1 つなら 0-1、2 つなら 1-1
            *game::round_wins[p1] = round_done >= 2 ? 1 : 0;
            *game::round_wins[p2] = round_done >= 1 ? 1 : 0;
        } else {
            *game::round_wins[p1] = 0;
            *game::round_wins[p2] = round_done;
        }
    }

    struct RankBounds {
        int32_t rank_max = 0;
        int32_t rank_inc = 0;
    };

    // メニューが触らなかった項目（untouched）は、ゲームが選んだ値を残す
    RankBounds RankBoundsFor(const THPracParam& param, GameMode mode, int32_t round_done)
    {
        if (mode == GameMode::match) {
            return {
                .rank_max = param.rank_max != untouched ? param.rank_max : *game::rank_max,
                .rank_inc = param.rank_inc != untouched ? param.rank_inc : *game::rank_inc,
            };
        }
        const RankValues r = CalcRank(mode, *game::stage, *game::difficulty, round_done);
        return { .rank_max = r.rank_max, .rank_inc = r.rank_inc };
    }

    void WriteMatchCpuLevels(const THPracParam& param)
    {
        for (const size_t side : both_sides) {
            const int32_t level = param.Side(side).cpu_lv;
            if (level != untouched)
                *game::cpu_level[side] = level;
        }
    }

    // 相手を選ぶ 0x415910 は Match の初期化の中から走るが、それが読む 2 つの値は、どちらも「これからメニューが作る値」になっていない
    // ラウンドは 0x41afb4 がもう 0 にしているし、0x415bd1 が調べる残機は PracticeGameSet の最後でやっと書かれる
    // だから 0x415910 が残していく CPU レベルと、それを 0x41ea8e で読む Extra の無敵タイマーは、「残機が無い通しの 1 ラウンド目」のものになっている
    // ここで、通しが実際に始まる値から選び直す
    void WriteStoryCpuLevel(const THPracParam& param, int32_t round_done)
    {
        const float lives = IsPresent(param.life)
            ? static_cast<float>(param.life)
            : (*game::p1_score_bundle)->lives;
        *game::cpu_level[p2] = StoryCpuLevel(*game::stage, *game::difficulty, round_done, lives > 0.0f);
    }

    void WriteRank(const THPracParam& param, RankBounds bounds)
    {
        // メニューの欄に打ち込んだ値も、リプレイの JSON から来た値も、ここで範囲に収まる
        *game::rank = RankInRange(param.rank);
        *game::rank_max = RankInRange(bounds.rank_max);
        *game::rank_inc = RankIncInRange(bounds.rank_inc);
        if (param.lily != untouched)
            *game::lily_timer = param.lily;
    }

    void WritePlayer(Player& player, const SideParam& param)
    {
        if (param.round_life != untouched)
            player.round_life = param.round_life;
        // 触らなかったゲージはそのままにする
        // Extra は満タンのゲージを配り、それに頼っているので、むやみに上書きする方が害が大きい
        if (IsPresent(param.gauge))
            player.gauge = static_cast<float>(param.gauge);
        if (param.card_lv != untouched)
            player.card_level = param.card_lv;
        if (param.boss_lv != untouched)
            player.boss_level = param.boss_lv;
    }

    void WriteStoryBundle(const THPracParam& param)
    {
        ScoreBundle* const bundle = *game::p1_score_bundle;
        if (IsPresent(param.life))
            bundle->lives = static_cast<float>(param.life);
        if (param.score != untouched)
            bundle->score = static_cast<int32_t>(param.score / score_unit);
    }

    // Match の初期化の最後、すべてのオブジェクトが組み立てられた後に走る
    // 必ず書くのは、ラウンドと勝ち数、ランクの 3 つの値、Story と Extra での 2P の CPU レベル
    // ほかは、メニューが触ったものだけを書く
    // ステージは、ここより先に PracticeStageSet が書いている
    void PracticeGameSet(const THPracParam& param)
    {
        const GameMode mode = *game::mode;
        const int32_t round_done = RoundsDone(param.round);

        WriteRoundCounters(mode, round_done);
        if (mode == GameMode::match)
            WriteMatchCpuLevels(param);
        else
            WriteStoryCpuLevel(param, round_done);
        WriteRank(param, RankBoundsFor(param, mode, round_done));
        // この時点では、両方の自機が組み立て終わっている
        // それでも空のポインタから参照を作ることだけはしないように、チェックしてから渡す
        for (const size_t side : both_sides) {
            Player* const player = *game::player[side];
            if (player)
                WritePlayer(*player, param.Side(side));
        }
        if (mode != GameMode::match)
            WriteStoryBundle(param);
    }

    // ------------------------------------------------------------------------------------
    // 通し中のスイッチ
    //
    // 無敵など、通し中に入れたり切ったりするもの
    // ------------------------------------------------------------------------------------

    // 出現するものの切り替え
    // 入っているのが普通なので、初期値は true
    struct Occurrence {
        bool lily = true;
        bool fairy = true;
        bool pellets_random = true;
        bool pellets_rival = true;
        bool large_bullets = true;
        bool spirits_random = true;
        bool spirits_rival = true;
        bool ex = true;
        bool lv2 = true;
        bool lv3 = true;
        bool boss = true;
    };

    // 2 つのウィンドウ（練習時メニュー、Backspace メニュー）が書き、フックが読むスイッチ
    // 置き場所を 1 つにしてあるので、2 つのウィンドウが食い違うことは無い
    struct Switches {
        PerSide<bool> invincible {};
        PerSide<bool> infinite_round_life {};
        PerSide<bool> charge_lock {};
        PerSide<bool> cpu_attack_lock {};
        bool rank_lock = false;
        Occurrence occurrence;
        bool everlasting_bgm = false;
    };
    Switches thSwitches;

    // side は、ゲームのメモリから読んだサイドの番号
    // 0 と 1 以外なら、どちらでもない
    bool IsOn(PerSide<bool> flags, uint32_t side)
    {
        return side < flags.size() && flags[side];
    }

    bool IsCpu(size_t side)
    {
        return *game::cpu[side] != nullptr;
    }

    PATCH_ST(th09_ranklock, site::rank_lock, "EB");

    // ------------------------------------------------------------------------------------
    // 練習時メニューのウィンドウの中身
    // ------------------------------------------------------------------------------------

    constexpr float frames_per_second = 60.0f;
    // 「-」「+」で動かす幅
    // RoundDown / RoundUp は 2 つの引数が同じ型でなければならない（template の T が 1 つ）ので、動かす値と同じ long で持つ
    constexpr long gauge_step = charge_level_step;

    // 即死
    // ライフを 0 にしてから、ゲーム自身の「やられた」処理を呼ぶ
    // その処理が溜め量とゲージに触るので、呼ぶ前に控えて 0 にし、呼んだ後に戻す
    void InstantDeath(Player& player)
    {
        player.round_life = 0;
        const float charge = player.charge;
        const float gauge = player.gauge;
        player.charge = 0.0f;
        player.gauge = 0.0f;
        KillPlayer(player);
        player.charge = charge;
        player.gauge = gauge;
    }

    // 無敵と即死
    // 即死は、無敵が使う 2 行の右半分に並べる
    void ShowInvincibility(PerSide<Player*> players)
    {
        const float second_column = ImGui::GetContentRegionAvail().x * 0.5f;
        ImGui::TextUnformatted(S(TH_MUTEKI));
        ImGui::SameLine(second_column);
        ImGui::TextUnformatted(S(TH09_INSTANT_DEATH));

        ImGui::PushID(TH_MUTEKI);
        for (const size_t side : both_sides) {
            if (side != p1)
                ImGui::SameLine();
            ImGui::Checkbox(S(side_label[side]), &thSwitches.invincible[side]);
        }
        ImGui::PopID();

        ImGui::SameLine(second_column);
        ImGui::PushID(TH09_INSTANT_DEATH);
        for (const size_t side : both_sides) {
            if (side != p1)
                ImGui::SameLine();
            if (ImGui::Button(S(side_label[side])))
                InstantDeath(*players[side]);
        }
        ImGui::PopID();
    }

    void ShowRoundLife(PerSide<Player*> players)
    {
        ImGui::PushID(TH_HEALTH);
        ImGui::TextUnformatted(S(TH_HEALTH));
        for (const size_t side : both_sides) {
            ImGui::PushID(side_label[side]);
            ImGui::SliderInt("", &players[side]->round_life, round_life_min, round_life_max, S(side_format_int[side]));
            ImGui::SameLine();
            ImGui::Checkbox(S(TH09_LOCK), &thSwitches.infinite_round_life[side]);
            ImGui::PopID();
        }
        ImGui::PopID();
    }

    // ゲージ 1 本ぶん
    // スライダー、100 刻みの「-」「+」、固定のチェックの順に並べる
    void ShowChargeGauge(Player& player, bool& lock)
    {
        // どちらのサイドかは、自機が自分で持っている番号で決める
        const size_t side = player.side != 0 ? p2 : p1;
        ImGui::PushID(side_label[side]);
        {
            // 「-」「+」を正方形にするため、この 3 つを描く間だけ枠の余白を詰める
            ImGuiStyle& style = ImGui::GetStyle();
            const ImVec2 saved_padding = style.FramePadding;
            style.FramePadding.x = style.FramePadding.y;
            defer(style.FramePadding = saved_padding);

            const float button_size = ImGui::GetFrameHeight();
            const float spacing = style.ItemInnerSpacing.x;
            // static_cast は念のため
            // 定数の 400 なので、外しても値は変わらず、警告も出ない
            ImGui::SliderFloat("", &player.gauge, 0.0f, static_cast<float>(gauge_max), S(side_format_float[side]));
            ImGui::SameLine(0.0f, spacing);
            if (ImGui::Button("-", ImVec2(button_size, button_size)) && player.gauge > 0.0f) {
                // 1 引いてから切り捨てるので、ちょうど 100 の倍数のときも 1 段下がる
                const long lowered = static_cast<long>(player.gauge - 1.0f);
                player.gauge = static_cast<float>(RoundDown(lowered, gauge_step));
            }
            ImGui::SameLine(0.0f, spacing);
            if (ImGui::Button("+", ImVec2(button_size, button_size)) && player.gauge < gauge_max) {
                const long raised = static_cast<long>(player.gauge + 1.0f);
                player.gauge = static_cast<float>(RoundUp(raised, gauge_step));
            }
        }
        ImGui::SameLine();
        ImGui::PushID(TH09_LOCK);
        ImGui::Checkbox("", &lock);
        ImGui::PopID();
        if (ImGui::IsItemHovered()) {
            ImGui::BeginTooltip();
            ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
            ImGui::TextUnformatted(S(TH09_LOCK));
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
        ImGui::PopID();
    }

    void ShowChargeGauges(PerSide<Player*> players)
    {
        ImGui::PushID(TH09_CHARGE_GAUGE);
        ImGui::TextUnformatted(S(TH09_CHARGE_GAUGE));
        for (const size_t side : both_sides)
            ShowChargeGauge(*players[side], thSwitches.charge_lock[side]);
        ImGui::PopID();
    }

    // CPU が次に撃つチャージ攻撃
    // CPU のサイドだけに出す
    void ShowCpuNextCharge(PerSide<Player*> players)
    {
        ImGui::PushID(TH09_CPU_NEXT_CHARGE);
        ImGui::TextUnformatted(S(TH09_CPU_NEXT_CHARGE));
        for (const size_t side : both_sides) {
            if (!IsCpu(side))
                continue;
            Player& player = *players[side];
            ImGui::PushID(side_label[side]);
            int level = static_cast<int>(player.cpu_next_charge) / charge_level_step;
            if (ImGui::SliderInt(S(side_label[side]), &level, charge_level_min, charge_level_max))
                player.cpu_next_charge = static_cast<float>(level * charge_level_step);
            ImGui::SameLine();
            ImGui::Checkbox(S(TH09_LOCK), &thSwitches.cpu_attack_lock[side]);
            ImGui::PopID();
        }
        ImGui::PopID();
    }

    void ShowRank()
    {
        ImGui::PushID(TH09_RANK);
        ImGui::TextUnformatted(S(TH09_RANK));
        // 3 つの欄はゲームのメモリへ直に書く
        // しかも入力欄は、打っている途中の値もそのまま書く
        // だから、ゲームが次に読む前に範囲へ戻す
        //
        // 戻すのは、触った欄の値だけ
        // 上限の欄で 22 を 16 に打ち直すと、途中で上限が 1 になる瞬間がある
        // そこでランクまで上限に合わせて下げると、ランクが 1 に潰れて戻らなくなる
        // 上限を越えたランクは、次に上がるときにゲームが自分で上限へ戻す（0x41ac8c の比較）
        if (ImGui::SliderInt(S(TH09_RANK), game::rank.Ptr(), rank_floor, *game::rank_max))
            *game::rank = RankInRange(*game::rank);
        if (ImGui::InputInt(S(TH09_RANK_MAX), game::rank_max.Ptr(), 1, 5))
            *game::rank_max = RankInRange(*game::rank_max);
        if (ImGui::InputInt(S(TH09_RANK_INC), game::rank_inc.Ptr(), 1, 1))
            *game::rank_inc = RankIncInRange(*game::rank_inc);
        if (ImGui::Checkbox(S(TH09_LOCK), &thSwitches.rank_lock))
            th09_ranklock.Toggle(thSwitches.rank_lock);
        ImGui::PopID();
    }

    // 見出しの下に、1P と 2P のレベルのスライダーを 1 本ずつ
    void ShowLevelPair(th_glossary_t heading, int32_t& level_p1, int32_t& level_p2)
    {
        ImGui::PushID(heading);
        ImGui::TextUnformatted(S(heading));
        ImGui::SliderInt(S(TH09_P1), &level_p1, level_min, level_max);
        ImGui::SliderInt(S(TH09_P2), &level_p2, level_min, level_max);
        ImGui::PopID();
    }

    // タイマー 1 本を「あと何秒」で出す
    // 数えられていないタイマーは、その旨を出す
    void ShowCpuTimer(th_glossary_t name, int32_t timer, int32_t seconds)
    {
        if (timer == cpu_timer_idle) {
            ImGui::Text(S(TH09_CPU_TIMER_IDLE), S(name));
            return;
        }
        const float left = static_cast<float>(seconds) - static_cast<float>(timer) / frames_per_second;
        ImGui::Text(S(TH09_CPU_TIMER_FORMAT), S(name), std::max(left, 0.0f));
    }

    th_glossary_t DodgeModeName(DodgeMode mode)
    {
        switch (mode) {
        case DodgeMode::take_hit:
            return TH09_CPU_MODE_HIT;
        case DodgeMode::standstill:
            return TH09_CPU_STANDSTILL;
        // 資料に無い値が来たら、今までどおり詰みクイックとして出す
        case DodgeMode::quick:
        default:
            return TH09_CPU_QUICK;
        }
    }

    // CPU が「避けるのをやめる」までに数えている 2 つのタイマー
    void ShowCpuTimers(size_t side, const Player& player)
    {
        const CpuTimerRow& row = game::cpu_timers[*game::cpu_level[side]];
        const size_t column = RoundLifeColumn(player.round_life);

        ImGui::PushID(side_label[side]);
        ImGui::Text("%s  ", S(side_label[side]));
        ImGui::SameLine();
        ImGui::Text(S(TH09_CPU_DODGE_MODE), S(DodgeModeName(player.cpu_dodge_mode)));
        ImGui::Indent();
        ShowCpuTimer(TH09_CPU_QUICK, player.cpu_quick_timer, row.quick_seconds[column]);
        ShowCpuTimer(TH09_CPU_MODE_HIT, player.cpu_take_hit_timer, row.take_hit_seconds[column]);
        ImGui::Unindent();
        ImGui::PopID();
    }

    // CPU はどちらのサイドにもなりうるので、レベルもタイマーも「CPU のポインタが入っているサイド」に付いていく
    // Story と Extra は 2P だけを CPU にする
    // Match は片方・両方・どちらでもない、のどれもありうる
    void ShowCpu(PerSide<Player*> players)
    {
        ImGui::PushID(TH09_CPU_LEVEL);
        ImGui::TextUnformatted(S(TH09_CPU_LEVEL));
        for (const size_t side : both_sides) {
            if (IsCpu(side))
                ImGui::SliderInt(S(side_label[side]), game::cpu_level[side].Ptr(), cpu_level_min, cpu_level_max);
        }
        ImGui::PopID();

        // どちらのタイマーも、自分のモードが動いている間だけ 1 秒に 60 ずつ進む
        // 人が操作しているサイドには、このどれも無い
        // だから CPU のサイドにしか行を出さない
        ImGui::PushID(TH09_CPU_TIMERS);
        ImGui::TextUnformatted(S(TH09_CPU_TIMERS));
        ImGui::Indent();
        for (const size_t side : both_sides) {
            if (IsCpu(side))
                ShowCpuTimers(side, *players[side]);
        }
        ImGui::Unindent();
        ImGui::PopID();
    }

    void ShowMisc()
    {
        ImGui::PushID(TH09_MISC);
        ImGui::TextUnformatted(S(TH09_MISC));
        ImGui::InputInt(S(TH09_LILY_TIMER), game::lily_timer.Ptr(), 1, 3);
        ImGui::PopID();
    }

    void ShowOccurrence()
    {
        if (!BeginOptGroup<TH09_OCCURENCE>())
            return;
        Occurrence& o = thSwitches.occurrence;
        ImGui::Checkbox(S(TH09_O_LILY), &o.lily);
        ImGui::Checkbox(S(TH09_O_FAIRY), &o.fairy);
        ImGui::Checkbox(S(TH09_O_PELLETS_RANDOM), &o.pellets_random);
        ImGui::Checkbox(S(TH09_O_PELLETS_RIVAL), &o.pellets_rival);
        ImGui::Checkbox(S(TH09_O_LARGE_BULLETS), &o.large_bullets);
        ImGui::Checkbox(S(TH09_O_SPIRITS_RANDOM), &o.spirits_random);
        ImGui::Checkbox(S(TH09_O_SPIRITS_RIVAL), &o.spirits_rival);
        ImGui::Checkbox(S(TH09_O_EX), &o.ex);
        ImGui::Checkbox(S(TH09_O_LV2), &o.lv2);
        ImGui::Checkbox(S(TH09_O_LV3), &o.lv3);
        ImGui::Checkbox(S(TH09_O_BOSS), &o.boss);
        EndOptGroup();
    }

    void ShowBulletStats(const BulletManager& bullets)
    {
        ImGui::TextUnformatted(S(TH_BULLETS));
        ImGui::Indent();
        ImGui::Text(S(TH09_STAT_B_FAIRY), bullets.fired_by_fairy);
        ImGui::Text(S(TH09_STAT_B_RIVAL), bullets.fired_by_rival);
        ImGui::Text(S(TH09_STAT_B_TOTAL), bullets.fired_total);
        ImGui::Unindent();
    }

    // BeginOptGroup は「見出しごとに別の関数」を作るテンプレートなので、1P と 2P をループにはまとめられない
    void ShowStats()
    {
        ImGui::TextUnformatted(S(TH09_STATS));
        if (BeginOptGroup<TH09_PLAYER_1>()) {
            ShowBulletStats(**game::bullet_manager[p1]);
            EndOptGroup();
        }
        if (BeginOptGroup<TH09_PLAYER_2>()) {
            ShowBulletStats(**game::bullet_manager[p2]);
            EndOptGroup();
        }
    }

    class TH09Tools : public Gui::GameGuiWnd {
        TH09Tools()
        {
            SetWndFlag(ImGuiWindowFlags_NoCollapse);
            SetFade(0.8f, 0.8f);
            SetStyle(ImGuiStyleVar_WindowRounding, 0.0f);
            SetStyle(ImGuiStyleVar_WindowBorderSize, 0.0f);
            SetSize(320, 480);
            SetAutoSpacing(true);
            SetItemWidthRel(0.0f);
            ApplyLocale();
        }
        SINGLETON(TH09Tools);

    private:
        // コンストラクタからは仮想関数を呼ばず、こちらを直接呼ぶ
        void ApplyLocale()
        {
            SetTitle(S(TH09_TOOLS_TITLE));
        }
        void OnLocaleChange() override
        {
            ApplyLocale();
        }
        void OnContentUpdate() override
        {
            const PerSide<Player*> players { *game::player[p1], *game::player[p2] };
            // 下の行はどれも 2 人の自機を通して読む
            // ステージを組み立てている途中で自機がまだ無い frame には、このウィンドウが出すものは無い
            if (!players[p1] || !players[p2])
                return;
            const bool any_cpu = IsCpu(p1) || IsCpu(p2);

            ShowInvincibility(players);
            ShowRoundLife(players);
            ShowChargeGauges(players);
            if (any_cpu)
                ShowCpuNextCharge(players);
            ShowRank();
            ShowLevelPair(TH09_LV_RANK, players[p1]->card_level, players[p2]->card_level);
            ShowLevelPair(TH09_BOSS_RANK, players[p1]->boss_level, players[p2]->boss_level);
            if (any_cpu)
                ShowCpu(players);
            ShowMisc();
            ShowOccurrence();
            ShowStats();
        }
    };

    // ------------------------------------------------------------------------------------
    // 練習中だけ掛けるフック
    // ------------------------------------------------------------------------------------

    // 下の 2 つは、フックの中身を関数として書いたもの
    // EHOOK_DY の中身と同じ形（引数は pCtx と self、呼び方は __fastcall）で、枠組みが決めている
    // self は使わないので、[[maybe_unused]] で「使わなくてよい」と言っておく
    //
    // ゲージを固定しているサイドでは、溜め量とゲージの書き換えを飛ばす
    // esi が自機
    void __fastcall th09_chargelock_write(PCONTEXT pCtx, [[maybe_unused]] HookCtx* self)
    {
        if (IsOn(thSwitches.charge_lock, GameRef<Player>(pCtx->Esi).side))
            pCtx->Eip += charge_write_length;
    }

    // ゲージを固定しているサイドでは、ゲージを減らす関数を何もせずに戻らせる
    // ecx が自機
    // 戻るときに、引数 1 つぶんの 4 バイトも片づける（「ret 4」と同じ）
    void __fastcall th09_chargelock_spend(PCONTEXT pCtx, [[maybe_unused]] HookCtx* self)
    {
        if (IsOn(thSwitches.charge_lock, GameRef<Player>(pCtx->Ecx).side))
            ReturnFromFunction(*pCtx, sizeof(uint32_t));
    }

    // 同じ関数を何か所にも掛けるためのフックを作る
    // 本家はマクロ（CHARGELOCK_BOMB / CHARGELOCK_RET）で作っているものを、コンパイル時に計算できる関数にした
    constexpr HookCtx ChargeLockWriteHook(uintptr_t address)
    {
        return { .addr = address, .callback = th09_chargelock_write, .data = PatchHookImpl(6) };
    }
    constexpr HookCtx ChargeLockSpendHook(uintptr_t address)
    {
        return { .addr = address, .callback = th09_chargelock_spend, .data = PatchHookImpl(1) };
    }

    // PracHookの構造体を定義
    HOOKSET_DEFINE(TH09PracHook)
        EHOOK_DY(th09_invincible, site::invincible, 5, {
            if (IsOn(thSwitches.invincible, GameRef<Player>(pCtx->Esi).side))
                pCtx->Eip = site::invincible_skip;
        })
        EHOOK_DY(th09_infhealth, site::infinite_round_life, 3, {
            if (IsOn(thSwitches.infinite_round_life, GameRef<Player>(pCtx->Esi).side))
                pCtx->Eip = site::infinite_round_life_skip;
        })
        // ここの esi は自機ではなく、自機に埋め込まれた CPU のオブジェクト
        EHOOK_DY(th09_cpu_lock_attack, site::cpu_attack_lock, 6, {
            if (IsOn(thSwitches.cpu_attack_lock, CpuToPlayer(pCtx->Esi).side))
                pCtx->Eip = site::cpu_attack_lock_skip;
        })
        EHOOK_DY(th09_o_lily, site::o_lily, 5, {
            if (!thSwitches.occurrence.lily)
                pCtx->Eip = site::o_lily_skip;
        })
        EHOOK_DY(th09_o_fairy, site::o_fairy, 1, {
            if (!thSwitches.occurrence.fairy)
                pCtx->Eip = site::o_fairy_skip;
        })
        EHOOK_DY(th09_o_pellets_random, site::o_pellets_random, 2, {
            if (!thSwitches.occurrence.pellets_random)
                pCtx->Eip = site::o_pellets_random_skip;
        })
        EHOOK_DY(th09_o_pellets_rival, site::o_pellets_rival, 3, {
            if (!thSwitches.occurrence.pellets_rival)
                pCtx->Eip = site::o_pellets_rival_skip;
        })
        EHOOK_DY(th09_o_large_bullets, site::o_large_bullets, 3, {
            if (!thSwitches.occurrence.large_bullets)
                pCtx->Eip = site::o_large_bullets_skip;
        })
        EHOOK_DY(th09_o_spirits_random, site::o_spirits_random, 6, {
            if (!thSwitches.occurrence.spirits_random)
                pCtx->Eip = site::o_spirits_random_skip;
        })
        EHOOK_DY(th09_o_spirits_rival, site::o_spirits_rival, 4, {
            if (!thSwitches.occurrence.spirits_rival)
                pCtx->Eip = site::o_spirits_rival_skip;
        })
        EHOOK_DY(th09_o_ex, site::o_ex, 3, {
            if (!thSwitches.occurrence.ex)
                pCtx->Eip = site::o_ex_skip;
        })
        EHOOK_DY(th09_o_lv2, site::o_lv2, 1, {
            if (!thSwitches.occurrence.lv2)
                ReturnFromFunction(*pCtx);
        })
        EHOOK_DY(th09_o_lv3, site::o_lv3, 1, {
            if (!thSwitches.occurrence.lv3)
                ReturnFromFunction(*pCtx);
        })
        EHOOK_DY(th09_o_boss, site::o_boss, 1, {
            if (!thSwitches.occurrence.boss)
                ReturnFromFunction(*pCtx);
        })
        EHOOK_DY(th09_unpause, site::unpause, 7, {
            ImGui::SetWindowFocus(nullptr);
        })
        ChargeLockWriteHook(site::charge_write[0]),
        ChargeLockWriteHook(site::charge_write[1]),
        ChargeLockWriteHook(site::charge_write[2]),
        ChargeLockWriteHook(site::charge_write[3]),
        ChargeLockWriteHook(site::charge_write[4]),
        ChargeLockWriteHook(site::charge_write[5]),
        ChargeLockWriteHook(site::charge_write[6]),
        ChargeLockWriteHook(site::charge_write[7]),
        ChargeLockSpendHook(site::charge_spend[0]),
        ChargeLockSpendHook(site::charge_spend[1]),
    HOOKSET_ENDDEF()

    void EnablePracHook()
    {
        EnableAllHooks(TH09PracHook);
    }
    void DisablePracHook()
    {
        DisableAllHooks(TH09PracHook);
    }

    // ------------------------------------------------------------------------------------
    // Backspace メニュー
    // ------------------------------------------------------------------------------------

    // 行に付けるキー
    // 画面に出す文字と、仮想キーコードの組
    struct RowKey {
        const char* text;
        int vkey;
    };
    constexpr RowKey key_f1 { "F1", VK_F1 };
    constexpr RowKey key_f2 { "F2", VK_F2 };
    constexpr RowKey key_f3 { "F3", VK_F3 };
    constexpr RowKey key_f4 { "F4", VK_F4 };
    constexpr RowKey key_f5 { "F5", VK_F5 };
    constexpr RowKey key_f6 { "F6", VK_F6 };

    // 行の文字を描く
    // GuiHotKey が描く行と同じ形で、入っている間は緑の [ ] で囲む
    // detail は、入っているときに後ろへ付ける文字（どちらのサイドか、など）
    // 無ければ nullptr
    // この上に RowPressed が透明なボタンを重ねるので、描いたらカーソルを元に戻す
    void RowLabel(RowKey key, th_glossary_t name, bool on, const char* detail = nullptr)
    {
        const ImVec4 green { 0.0f, 1.0f, 0.0f, 1.0f };
        const ImVec2 cursor = ImGui::GetCursorPos();
        if (!on)
            ImGui::Text("%s: %s", key.text, S(name));
        else if (detail)
            ImGui::TextColored(green, "[%s: %s] %s", key.text, S(name), detail);
        else
            ImGui::TextColored(green, "[%s: %s]", key.text, S(name));
        ImGui::SetCursorPos(cursor);
    }

    // 行がクリックされたか、そのキーが押されたか
    // キーの状態は毎 frame 進める必要があるので、クリックされた frame にもキーを必ず尋ねる
    bool RowPressed(RowKey key)
    {
        const ImVec2 size {
            ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x * 2,
            ImGui::GetTextLineHeight(),
        };
        const bool clicked = ImGui::InvisibleButton(key.text, size);
        const bool key_down_now = Gui::KeyboardInputUpdate(key.vkey) == 1;
        return clicked || key_down_now;
    }

    // どちらのサイドに入っているかを出す行
    // 押すたびに 切 → 1P → 2P → 両方 → 切 と進む
    bool SideRow(RowKey key, th_glossary_t name, PerSide<bool>& on)
    {
        const char* which = nullptr;
        if (on[p1] && on[p2])
            which = S(TH09_BOTH);
        else if (on[p1])
            which = S(TH09_P1);
        else if (on[p2])
            which = S(TH09_P2);
        RowLabel(key, name, which != nullptr, which);
        if (!RowPressed(key))
            return false;

        if (!on[p1] && !on[p2])
            on = { true, false };
        else if (on[p1] && !on[p2])
            on = { false, true };
        else if (!on[p1] && on[p2])
            on = { true, true };
        else
            on = { false, false };
        return true;
    }

    // 入・切だけの行
    bool PlainRow(RowKey key, th_glossary_t name, bool& on)
    {
        RowLabel(key, name, on);
        if (!RowPressed(key))
            return false;
        on = !on;
        return true;
    }

    // 練習時メニューのウィンドウは、「CPU が次に撃つチャージ攻撃」のスライダーと、「ゲームに自分で選ばせない」固定とを組にしている
    // この行は 1 行でその両方をする
    // 止まった所のレベルが書かれ、最後の 1 押しで選ぶ権利をゲームに返す
    // Story と Extra で CPU になるのは相手だけなので、書く先はそのサイドになる
    // 押すたびに C1 → C2 → C3 → C4 → ゲームに任せる、と進む
    bool CpuChargeRow(RowKey key)
    {
        if (!IsCpu(p1) && !IsCpu(p2))
            return false;
        const size_t side = IsCpu(p1) ? p1 : p2;
        Player* const player = *game::player[side];
        // どちらが CPU かは、自機ができる前に決まる
        // リトライは「CPU のポインタは入っているが、自機はまだ無い」ステージを 1 frame だけ返す
        // その 1 frame で落ちるので、上のチェックだけでは足りない
        if (!player)
            return false;
        bool& lock = thSwitches.cpu_attack_lock[side];
        int32_t level = static_cast<int32_t>(player->cpu_next_charge) / charge_level_step;

        std::array<char, 16> level_text {};
        std::snprintf(level_text.data(), level_text.size(), "C%d", level);
        RowLabel(key, TH09_CPU_NEXT_CHARGE, lock, level_text.data());
        if (!RowPressed(key))
            return false;

        if (!lock || level >= charge_level_max) {
            lock = !lock;
            level = charge_level_min;
        } else {
            ++level;
        }
        if (lock)
            player->cpu_next_charge = static_cast<float>(level * charge_level_step);
        return true;
    }

    // Story と Extra が、練習時メニューのウィンドウの代わりにもらうもの
    // ここのスイッチはどれも、ゲームがするはずだった被弾・ダメージ・チャージを取り去る
    // だからリプレイが覚えている入力は、もう同じ通しには行き着かない
    // 永続 BGM だけは例外で、音にしか触らない
    class THOverlay : public Gui::GameGuiWnd {
        THOverlay()
        {
            SetTitle("Mod Menu");
            SetFade(0.5f, 0.5f);
            SetPos(10.0f, 10.0f);
            SetSize(0.0f, 0.0f);
            SetWndFlag(
                ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav);
        }
        SINGLETON(THOverlay);

    private:
        void OnContentUpdate() override
        {
            // 練習中だけ掛けるフックは、開始時メニューを通らなかった通しでは外れている
            // どれかのスイッチを入れたら、ここで掛ける
            // フックはどれも自分のスイッチを読み、切れている間は何もしないので、掛けるだけなら通しは変わらない
            //
            // 「touched |= 行」は「どれか 1 つでも true なら true」
            // 「||」で書くと、左が true になった所で右の行が呼ばれなくなり、その行が描かれなくなる
            bool touched = false;
            touched |= SideRow(key_f1, TH_MUTEKI, thSwitches.invincible);
            touched |= SideRow(key_f2, TH09_INF_HEALTH, thSwitches.infinite_round_life);
            touched |= SideRow(key_f3, TH09_INF_GAUGE, thSwitches.charge_lock);
            touched |= CpuChargeRow(key_f4);
            if (touched)
                EnablePracHook();

            PlainRow(key_f5, TH_EL_BGM, thSwitches.everlasting_bgm);

            // Match には、前からあった練習時メニューのウィンドウを、1 段奥に残してある
            // Story と Extra には出さない
            // 得点の付く通しがもらうのは、このメニューだけ
            TH09Tools& tools = TH09Tools::singleton();
            bool tools_open = tools.IsOpen();
            bool tools_moved = false;
            if (thRun.tools_allowed)
                tools_moved = PlainRow(key_f6, TH09_TOOLS_OPEN, tools_open);

            if (!tools_moved)
                return;
            // 練習時メニューのウィンドウは画面の半分を覆うので、2 つを同時には出さない
            Close();
            if (tools_open)
                tools.Open();
            else
                tools.Close();
        }
    };

    // ------------------------------------------------------------------------------------
    // 開始時メニュー
    // ------------------------------------------------------------------------------------

    // 開始時メニューが「そのままにしておける」項目は、それぞれ動かされたかどうかを覚える
    // 動かされなかった項目について、FillParam が PracticeGameSet へ「触っていない」を渡すため
    struct Touched {
        bool lives = false;
        bool score = false;
        bool lily = false;
        PerSide<bool> round_life {};
        PerSide<bool> gauge {};
        PerSide<bool> card_lv {};
        PerSide<bool> boss_lv {};
        bool rank_max = false;
        bool rank_inc = false;
    };

    // ゲームが自分で配る値
    // メニューが動かせる行すべての横に出す
    // 動かさなかった行はゲームの値のままになるので、その値が画面に書かれるのはここだけ
    // 表示のためだけに読む
    struct Defaults {
        int32_t round = 0;
        int32_t lives = 0;
        int32_t score = 0;
        int32_t lily = 0;
        PerSide<int32_t> round_life {};
        int32_t gauge = 0;
        int32_t card_lv = 0;
        int32_t rank = 0;
        int32_t rank_max = 0;
        int32_t rank_inc = 0;
        int32_t cpu_lv = 0;
    };

    // 前にメニューを開いたときのモードと難易度
    struct Visit {
        GameMode mode = GameMode::story;
        Difficulty difficulty = Difficulty::easy;

        // 「== で比べられるようにする。比べ方は、メンバーを順に全部比べる」という宣言
        bool operator==(const Visit&) const = default;
    };

    using IntSlider = Gui::GuiSlider<int, ImGuiDataType_S32>;
    using IntDrag = Gui::GuiDrag<int, ImGuiDataType_S32>;
    using ScoreDrag = Gui::GuiDrag<int64_t, ImGuiDataType_S64>;

    // 部品に値を入れる
    // GuiSlider と GuiDrag の SetValue は「const T&&」（一時的な値）で受け取るので、名前のある変数をそのままは渡せない
    // 値で受け取ってから、std::move で「一時的な値」として渡す
    // 部品の型ごとに 1 本ずつ書いた
    void SetWidget(IntSlider& widget, int value)
    {
        widget.SetValue(std::move(value));
    }
    void SetWidget(IntDrag& widget, int value)
    {
        widget.SetValue(std::move(value));
    }
    void SetWidget(ScoreDrag& widget, int64_t value)
    {
        widget.SetValue(std::move(value));
    }
    void SetBoth(PerSide<IntSlider>& rows, int value)
    {
        for (IntSlider& row : rows)
            SetWidget(row, value);
    }

    // GuiDrag は GuiSlider と違って、動いたかどうかを返さない
    // だから前後を比べる
    // IntDrag と ScoreDrag の両方に使うので、型を決めずに書く（テンプレート）
    template <typename Drag>
    bool DragMoved(Drag& drag)
    {
        const auto before = *drag;
        drag();
        return *drag != before;
    }

    // 行の横に灰色で出す
    // 動かした行でも、「何から動かしたか」が分かるように
    void ShowDefault(int32_t value)
    {
        ImGui::SameLine();
        ImGui::TextDisabled(S(TH09_DEFAULT), value);
    }

    // Match は 2 本先取なので、3 ラウンドを超えない
    // Story と Extra のステージは 1 本ずつ取っていき、CPU レベルの表 0x4a1500 は最大 8 ラウンドぶんで引かれる
    constexpr int match_rounds = 3;
    constexpr int story_rounds = 8;
    // Match は相手を自分で選ぶので、メニューが口を出せる抽選が無い
    constexpr int32_t no_character = -1;

    class THGuiPrac : public Gui::GameGuiWnd {
        THGuiPrac()
        {
            SetFade(0.8f, 0.1f);
            SetStyle(ImGuiStyleVar_WindowRounding, 0.0f);
            SetStyle(ImGuiStyleVar_WindowBorderSize, 0.0f);
            SetAutoSpacing(true);
            ApplyLocale();
        }
        SINGLETON(THGuiPrac);

    public:
        // menu_round_life は、オプション画面で選んだライフ
        // ゲームがこれを 0x4a8108 へコピーするのは、キャラ選択の 0x42578f とマップ選択の 0x4264ad で、どちらもこれを呼ぶフックより後
        // だから、メニューのオブジェクトから直接読んだものをもらう
        void OnOpen(GameMode game_mode, const PerSide<int32_t>& menu_round_life, int32_t character)
        {
            thPracParam.Reset();

            mCharacter = character;
            mGameMode = game_mode;
            mDifficulty = DifficultyFromIndex(*game::menu_difficulty);
            mMenuRoundLife = menu_round_life;
            SetModeDefaults();
            // Match はメニューが出ている間これを持ち続ける
            // Story と Extra は、ステージかラウンドが動くたびに SyncRank が渡し直す
            // 2 つの 0 は、ステージ（ステージ 1）と、済んだラウンドの数（1 ラウンド目）
            SetRankDefaults(CalcRank(mGameMode, 0, mDifficulty, 0));

            // 前に出たのと同じモード・同じ難易度へ戻ってきたなら、そこで作った設定を残す
            // 行の横の「既定」は、それでも上で計算し直している
            // そうしないと、オプション画面へ寄り道した後に、前の訪問のときの値を出し続けることになる
            const Visit visit { mGameMode, mDifficulty };
            if (mLastVisit == visit)
                return;
            mLastVisit = visit;
            ResetRows();
        }

        void FillParam()
        {
            thPracParam.mode = *mMode;
            if (!thPracParam.IsPractice())
                return;

            // 触ったかどうかを見ずに書くのは、ステージ・ラウンド・ランク・難易度・相手の 5 つ
            // 相手は、「ランダム」を選んだときと Match では absent になる
            thPracParam.stage = *mStage;
            thPracParam.round = *mRound;
            thPracParam.rank = *mRank;
            thPracParam.difficulty = *mDiff;
            thPracParam.rival = SelectedRival();
            // 触っていない項目は「触っていない」の印を渡し、ゲームが配る値を残させる
            // これが効くのは Extra
            // Extra はライフ 1・満タンのゲージで始まり、そこへ
            // Story の既定値を上書きすると壊れる
            thPracParam.life = mTouched.lives ? *mLives : absent;
            thPracParam.score = mTouched.score ? *mScore : untouched;
            thPracParam.lily = mTouched.lily ? *mLily : untouched;
            thPracParam.hp_p1 = mTouched.round_life[p1] ? *mRoundLife[p1] : untouched;
            thPracParam.hp_p2 = mTouched.round_life[p2] ? *mRoundLife[p2] : untouched;
            thPracParam.gauge_p1 = mTouched.gauge[p1] ? *mGauge[p1] : absent;
            thPracParam.gauge_p2 = mTouched.gauge[p2] ? *mGauge[p2] : absent;
            thPracParam.card_lv_p1 = mTouched.card_lv[p1] ? *mCardLv[p1] : untouched;
            thPracParam.card_lv_p2 = mTouched.card_lv[p2] ? *mCardLv[p2] : untouched;
            thPracParam.boss_lv_p1 = mTouched.boss_lv[p1] ? *mBossLv[p1] : untouched;
            thPracParam.boss_lv_p2 = mTouched.boss_lv[p2] ? *mBossLv[p2] : untouched;
            if (mGameMode != GameMode::match)
                return;

            thPracParam.rank_max = mTouched.rank_max ? *mRankMax : untouched;
            thPracParam.rank_inc = mTouched.rank_inc ? *mRankInc : untouched;
            // この 2 つは、動かすまで 0 のまま
            // スライダーが 0 から始まる
            thPracParam.cpu_lv_p1 = *mCpuLv[p1];
            thPracParam.cpu_lv_p2 = *mCpuLv[p2];
        }

    private:
        // どの行も、ゲームが配るはずだった値で開く
        // 誰も触らなかったメニューが、ゲームが始めようとしていた通しをそのまま頼むように
        void ResetRows()
        {
            const bool is_match = mGameMode == GameMode::match;
            *mStage = 0;
            *mDiff = DifficultyToIndex(mDifficulty);
            *mRival = 0;
            mRound.SetBound(1, is_match ? match_rounds : story_rounds);
            SetWidget(mRound, mDefault.round);
            SetWidget(mLives, mDefault.lives);
            mTouched = {};
            SetWidget(mScore, mDefault.score);
            SetWidget(mLily, mDefault.lily);
            for (const size_t side : both_sides)
                SetWidget(mRoundLife[side], mDefault.round_life[side]);
            SetBoth(mGauge, mDefault.gauge);
            SetBoth(mCpuLv, mDefault.cpu_lv);
            // カードとボスの 2 組は、両サイドとも、ランクの表が配る 1 つのカードレベルで始まる
            // 0x41b32a からの処理が、1 つのレジスタから 4 か所すべてへ書く
            SetBoth(mCardLv, mDefault.card_lv);
            SetBoth(mBossLv, mDefault.card_lv);
            SetWidget(mRankMax, mDefault.rank_max);
            SetWidget(mRankInc, mDefault.rank_inc);
            mRank.SetBound(rank_floor, mDefault.rank_max);
            SetWidget(mRank, mDefault.rank);
        }

        // 相手の一覧で選ばれている相手
        // 「ランダム」か、範囲の外なら absent
        int32_t SelectedRival()
        {
            const int selected = *mRival;
            if (selected < 0 || std::cmp_greater_equal(selected, mRivalIds.size()))
                return absent;
            return mRivalIds[static_cast<size_t>(selected)];
        }

        // Match の CPU レベルは、難易度ごとに 1 つ・どのラウンドでも同じ、4 つだけの表から取る（0x415ab6 が引く）
        // Story と Extra は、ステージごとの表から取る
        // 1 ラウンド目の列を分けるのは「残機があるか」で、0x415bd1 が調べる
        // Story は残機を持ってそこへ着き、Extra は 0x41b0c0 の fldz のせいで持たずに着くが、上の残機の行でどちらにも動かせる
        void SetCpuLevelDefault()
        {
            if (mGameMode == GameMode::match) {
                mDefault.cpu_lv = game::match_cpu_level[DifficultyToIndex(mDifficulty)];
                return;
            }
            mDefault.cpu_lv = StoryCpuLevel(*mStage, mDifficulty, RoundsDone(*mRound), *mLives > 0);
        }
        void SetRankDefaults(const RankValues& r)
        {
            mDefault.rank = r.rank;
            mDefault.rank_max = r.rank_max;
            mDefault.rank_inc = r.rank_inc;
            mDefault.card_lv = r.card_lv;
            SetCpuLevelDefault();
        }
        // 通しが何で始まるかは、モードで決まる
        // Story のメニューから Extra を頼むと、PracticeStageSet がモードも渡す
        // だから、どちらのモードとして読むかは難易度が決める
        GameMode EffectiveMode()
        {
            if (mGameMode == GameMode::story && DifficultyFromIndex(*mDiff) == Difficulty::extra)
                return GameMode::extra;
            return mGameMode;
        }
        void SetModeDefaults()
        {
            constexpr int32_t story_bonus_lives = 2;
            constexpr int32_t extra_round_life = 1;
            constexpr int32_t extra_gauge = gauge_max;
            constexpr int32_t normal_gauge = 100;

            const GameMode mode = EffectiveMode();
            // ラウンドのカウンタとリリーのタイマーは 0x41afb4 と 0x41afa2 が 0 にする
            // 得点は、0x41b069 のループが確保して 0 で埋めるまとまりの中にある
            // ラウンドは 1 始まりで出すので、0 のままにしないのはこれだけ
            mDefault = {};
            mDefault.round = 1;
            // 残機を配るのは Story だけ
            // 0x41b0ab がオプション画面の数を読み、0x48ef5c にある 2 を足す
            // ほかのモードには 0x41b0c0 が 0 を渡す
            if (mode == GameMode::story)
                mDefault.lives = *game::menu_lives + story_bonus_lives;
            if (mode == GameMode::extra) {
                // Extra が始まる値（0x41ed81 と 0x41ed8b から）
                mDefault.round_life = { extra_round_life, extra_round_life };
                mDefault.gauge = extra_gauge;
            } else {
                mDefault.round_life = mMenuRoundLife;
                // ゲーム自身が配るゲージ（0x41ef72 から）
                mDefault.gauge = normal_gauge;
            }
        }

        // ウィンドウの中の既定はすべて難易度から計算するので、難易度が動いたら全部作り直す
        // SyncRank がステージとラウンドに対してするのと同じこと
        void ApplyDifficulty()
        {
            mDifficulty = DifficultyFromIndex(*mDiff);
            // 通しがどのモードに属するかも一緒に動きうる
            // 動けば、始まりの値もすべて動く
            SetModeDefaults();
            SetWidget(mLives, mDefault.lives);
            for (const size_t side : both_sides)
                SetWidget(mRoundLife[side], mDefault.round_life[side]);
            SetBoth(mGauge, mDefault.gauge);

            const RankValues r = CalcRank(EffectiveMode(), *mStage, mDifficulty, RoundsDone(*mRound));
            SetRankDefaults(r);
            mRank.SetBound(rank_floor, r.rank_max);
            SetWidget(mRank, r.rank);
            SetWidget(mRankMax, r.rank_max);
            SetWidget(mRankInc, r.rank_inc);
            SetBoth(mCardLv, r.card_lv);
            SetBoth(mBossLv, r.card_lv);
            SetBoth(mCpuLv, mDefault.cpu_lv);
        }

        // そのステージで当たりうる相手の一覧を作る
        // キャラとステージの両方で決まる
        // 歩く行はゲームの抽選が歩く行そのものなので、一覧は何かのコピーではなく、ゲームが引くはずだった中身
        // 毎 frame 作り直しても安いので、「前はどのキャラ・どのステージで作ったか」は覚えない
        void SyncRivals()
        {
            mRivalIds.clear();
            if (mGameMode != GameMode::match) {
                for (const int32_t rival : RivalsAt(mCharacter, *mStage)) {
                    if (IsCharacter(rival))
                        mRivalIds.push_back(rival);
                }
            }
            // 相手が 1 人しかいないステージは抽選ではないので、「ランダム」に意味が無い
            // 2 人以上のときだけ、先頭に足す
            if (mRivalIds.size() > 1)
                mRivalIds.insert(mRivalIds.begin(), absent);

            mRivalItems.clear();
            for (const int32_t id : mRivalIds)
                mRivalItems.push_back(id == absent ? TH09_RIVAL_RANDOM : CharacterName(id));
            // GuiCombo は、この印で一覧の終わりを知る
            mRivalItems.push_back(A0000ERROR_C);

            if (std::cmp_greater_equal(*mRival, mRivalIds.size()))
                *mRival = 0;
        }

        void SyncRank()
        {
            if (mGameMode == GameMode::match) {
                SetCpuLevelDefault();
                mRank.SetBound(rank_floor, *mRankMax);
                return;
            }
            const RankValues r = CalcRank(EffectiveMode(), *mStage, mDifficulty, RoundsDone(*mRound));
            SetRankDefaults(r);
            mRank.SetBound(rank_floor, r.rank_max);
            SetWidget(mRank, r.rank);
        }

        // コンストラクタからは仮想関数を呼ばず、こちらを直接呼ぶ
        void ApplyLocale()
        {
            SetTitle(S(TH_MENU));
            // 大きさは、1 人用の作品が開始時メニューに与えているくらい
            // それに、どの行の横にも出す「既定」の場所を足した（1 人用の作品には無い）
            // 行が部品に使わなかった幅に、ラベルと既定が入る
            // どれだけ空けるかは、その言語がこの組をどれだけ長く書くかで決まる
            // いちばん長いのは、Match の「ランクが上がる間隔」の行
            if (Gui::LocaleGet() == LOCALE_EN_US) {
                SetSizeRel(0.72f, 0.95f);
                SetPosRel(0.14f, 0.025f);
                SetItemWidthRel(-0.36f);
            } else {
                SetSizeRel(0.65f, 0.95f);
                SetPosRel(0.175f, 0.025f);
                SetItemWidthRel(-0.3f);
            }
        }
        void OnLocaleChange() override
        {
            ApplyLocale();
        }

        // 通しそのものの行
        // ステージかラウンドが動いたら true を返す
        // 1 行に 1 項目
        // メニューを列に分けると、「列の移動」と「値の変更」が同じ左右の入力に乗ってしまい、パッドではそれを分けられない
        bool ShowRunRows()
        {
            const bool is_match = mGameMode == GameMode::match;
            bool warp_changed = false;

            // Extra はモードであると同時に難易度でもあるので、Story と Extra の一覧には両方とも載せる
            // Match には載せない
            // Match が 0x415ab6 で引く CPU レベルの表は、難易度ごとに 1 つで、4 つしか無い
            if (mDiff(TH_DIFFICULTY, is_match ? TH09_DIFFICULTY_SELECT : TH09_DIFFICULTY_SELECT_EX))
                ApplyDifficulty();
            if (!is_match) {
                warp_changed |= mStage();
                SyncRivals();
                // 相手が 1 人でもいれば出す
                // 2 人以上かどうかは問わない
                if (!mRivalIds.empty())
                    mRival(TH09_RIVAL, mRivalItems.data());
            }
            warp_changed |= mRound();
            ShowDefault(mDefault.round);
            if (!is_match) {
                mTouched.lives |= mLives();
                ShowDefault(mDefault.lives);
                mTouched.score |= DragMoved(mScore);
                mScore.RoundDown(score_unit);
                ShowDefault(mDefault.score);
            }
            mRank();
            ShowDefault(mDefault.rank);
            mTouched.lily |= DragMoved(mLily);
            ShowDefault(mDefault.lily);
            return warp_changed;
        }

        // 1P と 2P が同じ部品を持つ項目
        // 組の名前は上の見出しが言い、行を見分けるのはプレイヤーの番号
        // 画面でも、ID の積み重ねでも同じ
        // 縦に積むので、1 行 1 項目のまま
        static void ShowSidePair(th_glossary_t heading, PerSide<IntSlider>& rows,
            PerSide<bool>& touched, const PerSide<int32_t>& defaults)
        {
            ImGui::PushID(heading);
            ImGui::TextUnformatted(S(heading));
            for (const size_t side : both_sides) {
                touched[side] |= rows[side]();
                ShowDefault(defaults[side]);
            }
            ImGui::PopID();
        }
        void ShowSideRows()
        {
            const PerSide<int32_t> gauge { mDefault.gauge, mDefault.gauge };
            const PerSide<int32_t> card_lv { mDefault.card_lv, mDefault.card_lv };
            ShowSidePair(TH_HEALTH, mRoundLife, mTouched.round_life, mDefault.round_life);
            ShowSidePair(TH09_CHARGE_GAUGE, mGauge, mTouched.gauge, gauge);
            ShowSidePair(TH09_LV_RANK, mCardLv, mTouched.card_lv, card_lv);
            ShowSidePair(TH09_BOSS_RANK, mBossLv, mTouched.boss_lv, card_lv);
        }

        // Match だけの行
        void ShowMatchRows()
        {
            if (!BeginOptGroup<TH09_UNIQUE, false>())
                return;
            ImGui::PushID(TH09_RANK);
            ImGui::TextUnformatted(S(TH09_RANK));
            mTouched.rank_max |= mRankMax();
            ShowDefault(mDefault.rank_max);
            mTouched.rank_inc |= DragMoved(mRankInc);
            ShowDefault(mDefault.rank_inc);
            ImGui::PopID();

            ImGui::PushID(TH09_CPU_LEVEL);
            ImGui::TextUnformatted(S(TH09_CPU_LEVEL));
            for (IntSlider& row : mCpuLv) {
                row();
                ShowDefault(mDefault.cpu_lv);
            }
            ImGui::PopID();
            EndOptGroup();
        }

        void OnContentUpdate() override
        {
            ImGui::TextUnformatted(S(TH_MENU));
            ImGui::Separator();

            mMode();
            if (*mMode == practice_off)
                return;

            const bool warp_changed = ShowRunRows();
            ImGui::Separator();
            ShowSideRows();

            if (mGameMode != GameMode::match) {
                if (warp_changed)
                    SyncRank();
                return;
            }
            SyncRank();
            ShowMatchRows();
        }

        Gui::GuiCombo mMode { TH_MODE, TH_MODE_SELECT };
        Gui::GuiCombo mDiff { TH_DIFFICULTY, TH09_DIFFICULTY_SELECT };
        Gui::GuiCombo mStage { TH_STAGE, TH09_STAGE_SELECT };
        // 一覧は、ステージが動くたびにゲーム自身の表から作るので、自分の選択肢の表は持たない
        Gui::GuiCombo mRival { TH09_RIVAL };
        // 「int { ... }」は、名前のある定数を「const int&&」へ渡すために、一時的な値を作っている
        IntSlider mRound { TH09_ROUND, 1, int { story_rounds } };
        // 0 は Extra と Match が始まる値
        // 7 は、エクステンドの 0x41aa0f が比べる上限
        IntSlider mLives { TH_LIFE, 0, 7 };
        ScoreDrag mScore { TH_SCORE, 0, 9999999990, 10, 100000000 };
        IntSlider mRank { TH09_RANK, int { rank_floor }, int { rank_ceiling } };
        IntDrag mLily { TH09_LILY_TIMER, 0, 19999, 1, 1000 };
        // 組の名前は上の見出しが言うので、行が持つのはプレイヤーの番号だけ
        PerSide<IntSlider> mRoundLife { { { TH09_P1, int { round_life_min }, int { round_life_max } },
            { TH09_P2, int { round_life_min }, int { round_life_max } } } };
        PerSide<IntSlider> mGauge { { { TH09_P1, 0, int { gauge_max }, 1, int { charge_level_step } },
            { TH09_P2, 0, int { gauge_max }, 1, int { charge_level_step } } } };
        PerSide<IntSlider> mCardLv { { { TH09_P1, int { level_min }, int { level_max } },
            { TH09_P2, int { level_min }, int { level_max } } } };
        PerSide<IntSlider> mBossLv { { { TH09_P1, int { level_min }, int { level_max } },
            { TH09_P2, int { level_min }, int { level_max } } } };
        // 引数は右辺値で受け取られるので、名前付きの定数は int { } で値にして渡す
        IntSlider mRankMax { TH09_RANK_MAX, int { rank_floor }, int { rank_ceiling } };
        IntDrag mRankInc { TH09_RANK_INC, 1, 9999, 1, 100 };
        // 0 は「動かしていない」の印
        // このスライダーだけは 0 から始まる
        PerSide<IntSlider> mCpuLv { { { TH09_P1, int { untouched }, int { cpu_level_max } },
            { TH09_P2, int { untouched }, int { cpu_level_max } } } };

        Touched mTouched {};
        Defaults mDefault {};
        // メニューが開いたときにキャラ選択が持っていたライフ
        // Story と Match の通しは、ここからライフをもらう
        PerSide<int32_t> mMenuRoundLife { 1, 1 };
        int32_t mCharacter = no_character;
        // 相手の一覧
        // mRivalIds は相手の番号（「ランダム」は absent）で、mRivalItems は同じ順の名前に、終わりの印を足したもの
        std::vector<int32_t> mRivalIds;
        std::vector<th_glossary_t> mRivalItems;
        GameMode mGameMode = GameMode::story;
        Difficulty mDifficulty = Difficulty::easy;
        std::optional<Visit> mLastVisit;
    };

    // ------------------------------------------------------------------------------------
    // リプレイ
    // ------------------------------------------------------------------------------------

    // ゲームが持つパスの文字コード（Shift_JIS）
    constexpr UINT game_code_page = 932;

    // ゲームが持つファイル名はどれも相対で、リプレイの「読む側」と「書く側」とでは、その解き方が違う
    // だから、こちらもそれぞれゲームと同じ解き方をする
    // ゲームは読むものには先に exe_dir を付ける（0x42adc0）
    // 保存の 0x420c60 だけはそうせず、名前をそのまま CreateFileA に渡すので、そのときの作業フォルダが基準になる
    // 逆の解き方で開いても、目に見えるエラーにはならない
    // ReplaySaveParam は OPEN_EXISTING で開き、黙って false を返すだけ
    std::wstring RepPathToRead(const char* rep_path)
    {
        std::string path(game::exe_dir.Ptr());
        path.append(rep_path);
        return mb_to_utf16(path.c_str(), game_code_page);
    }

    // 保存に渡された名前を、そのまま使う
    // ゲームがたったいま閉じたファイルを開き直すので、繰り返すべきなのは、ゲーム自身の解き方の方
    void THSaveReplay(const char* rep_name)
    {
        ReplaySaveParam(mb_to_utf16(rep_name, game_code_page).c_str(), thPracParam.GetJson());
    }

    // リプレイの一覧で起きる 3 つの場面
    // ほかの作品も、同じ 3 つにフックを掛けている
    enum class RepMenuEvent {
        // 一覧に入った
        entered,
        // 1 本を選んだ
        selected,
        // 再生を始めた
        started,
    };

    class THGuiRep : public Gui::GameGuiWnd {
        THGuiRep() = default;
        SINGLETON(THGuiRep);

    public:
        void OnMenuEvent(RepMenuEvent event)
        {
            switch (event) {
            case RepMenuEvent::entered:
                thPracParam.Reset();
                mRepParam.reset();
                break;
            case RepMenuEvent::selected:
                CheckReplay();
                break;
            case RepMenuEvent::started:
                if (mRepParam) {
                    thPracParam = *mRepParam;
                    // リプレイが録られたときの設定は、開始時メニューが頼むはずだった設定そのもの
                    // だから、これから組み立てられる通しを、メニューの決定と同じように「当てる」状態にする
                    // このファイルでパラメータを読む所はどこも、先に armed をチェックする
                    thRun.armed = true;
                }
                break;
            }
        }

    private:
        // 選ばれたリプレイに練習の設定が付いていれば、読んで控える
        void CheckReplay()
        {
            // 付いていなければ、控えも空にする
            // ほかの作品は、一覧へ戻ったときにしか消さない
            // それだと、設定付きのリプレイの後に設定なしのリプレイを選んだとき、前のリプレイの設定で通しが始まってしまう
            mRepParam.reset();

            const MainMenu& menu = **game::main_menu;
            const uint32_t slot = menu.rep_selected;
            if (slot >= menu.rep_paths.size())
                return;

            std::string json;
            THPracParam param;
            if (ReplayLoadParam(RepPathToRead(menu.rep_paths[slot].data()).c_str(), json) && param.ReadJson(json))
                mRepParam = param;
        }

        // 選んだリプレイに付いていた設定
        // 付いていなければ空
        std::optional<THPracParam> mRepParam;
    };

    // ------------------------------------------------------------------------------------
    // 詳細設定のウィンドウ
    // ------------------------------------------------------------------------------------

    // このバージョンの vpatch_th09.dll だけを相手にする
    constexpr std::array<uint64_t, 2> vpatch_hash { 8777309807944811310ull, 16244273824227920047ull };
    // vpatch_th09.dll の中の場所
    // 名前は、このファイルがそこに何をするかだけを言っている
    namespace vpatch {
        // 0 のときだけ、FPS をこちらで握る
        constexpr uintptr_t takeover_blocked = 0x17024;
        // FPS を読む所
        // 書くときは、もう 1 か所にも同じ値を書く
        constexpr uintptr_t fps = 0x17034;
        constexpr uintptr_t fps_second = 0x15a3c;
    }

    // adv_opt_ctx::fps_status の値
    // 枠組み（thprac_games.h）が決めている
    namespace fps_state {
        constexpr int wrong_vpatch = -1;
        constexpr int unavailable = 0;
        constexpr int thprac = 1;
        constexpr int vpatch = 2;
        constexpr int oilp = 3;
    }

    class THAdvOptWnd : public Gui::GameGuiWnd {
        THAdvOptWnd()
        {
            SetWndFlag(ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove);
            SetFade(0.8f, 0.8f);
            SetStyle(ImGuiStyleVar_WindowRounding, 0.0f);
            SetStyle(ImGuiStyleVar_WindowBorderSize, 0.0f);
            ApplyLocale();

            FpsInit();
        }
        // ほかの 4 つのウィンドウと同じ作り方にした
        // 本家は、UpdateAdvOptWindow の中の static なポインタに new で作っている
        // 作られる時機（最初に使われたとき）と、消されないことは変わらない
        SINGLETON(THAdvOptWnd);

    private:
        void FpsInit()
        {
            if (const HMODULE oilp = GetModuleHandleW(L"openinputlagpatch.dll")) {
                mOptCtx.vpatch_base = reinterpret_cast<uintptr_t>(oilp);
                OILPInit(mOptCtx);
                return;
            }

            const HMODULE vpatch_dll = GetModuleHandleW(L"vpatch_th09.dll");
            mOptCtx.vpatch_base = reinterpret_cast<uintptr_t>(vpatch_dll);
            if (!vpatch_dll) {
                mOptCtx.fps_status = fps_state::unavailable;
                return;
            }

            std::array<uint64_t, 2> hash {};
            CalcFileHash(L"vpatch_th09.dll", hash.data());
            if (hash != vpatch_hash) {
                mOptCtx.fps_status = fps_state::wrong_vpatch;
                return;
            }
            if (GameRef<int32_t>(mOptCtx.vpatch_base + vpatch::takeover_blocked) == 0) {
                mOptCtx.fps_status = fps_state::vpatch;
                mOptCtx.fps = GameRef<int32_t>(mOptCtx.vpatch_base + vpatch::fps);
            }
        }
        void FpsSet()
        {
            switch (mOptCtx.fps_status) {
            case fps_state::oilp:
                mOptCtx.oilp_set_game_fps(mOptCtx.fps);
                mOptCtx.oilp_set_replay_skip_fps(mOptCtx.fps_replay_fast);
                mOptCtx.oilp_set_replay_slow_fps(mOptCtx.fps_replay_slow);
                break;
            case fps_state::thprac:
                mOptCtx.fps_dbl = 1.0 / static_cast<double>(mOptCtx.fps);
                break;
            case fps_state::vpatch:
                GameRef<int32_t>(mOptCtx.vpatch_base + vpatch::fps_second) = mOptCtx.fps;
                GameRef<int32_t>(mOptCtx.vpatch_base + vpatch::fps) = mOptCtx.fps;
                break;
            default:
                break;
            }
        }

        // コンストラクタからは仮想関数を呼ばず、こちらを直接呼ぶ
        void ApplyLocale()
        {
            SetTitle(S(TH_SPELL_PRAC));
            switch (Gui::LocaleGet()) {
            case LOCALE_ZH_CN:
            case LOCALE_EN_US:
            case LOCALE_JA_JP:
                SetSizeRel(1.0f, 1.0f);
                SetPosRel(0.0f, 0.0f);
                SetItemWidthRel(-0.075f);
                SetAutoSpacing(true);
                break;
            default:
                break;
            }
        }
        void OnLocaleChange() override
        {
            ApplyLocale();
        }
        void OnContentUpdate() override
        {
            ImGui::TextUnformatted(S(TH_ADV_OPT));
            ImGui::Separator();
            ImGui::BeginChild("Adv. Options", ImVec2(0.0f, 0.0f));

            if (BeginOptGroup<TH_GAME_SPEED>()) {
                if (GameFPSOpt(mOptCtx))
                    FpsSet();
                EndOptGroup();
            }

            AboutOpt();
            ImGui::EndChild();
            ImGui::SetWindowFocus();
        }

        adv_opt_ctx mOptCtx;
    };

    // ウィンドウが開いているかを返す
    bool UpdateAdvOptWindow()
    {
        THAdvOptWnd& window = THAdvOptWnd::singleton();
        if (Gui::GetChordPressed(hotkeys.advanced_menu)) {
            if (window.IsOpen())
                window.Close();
            else
                window.Open();
        }
        window.Update();

        return window.IsOpen();
    }

    // ------------------------------------------------------------------------------------
    // トラッカー、リトライ
    // ------------------------------------------------------------------------------------

    // ミスの数はゲームが自分で数えているので、追いかけるためのフックは要らない
    // 0x417aaf の分岐が 1P のまとまりから残機を 1 つ引き、すぐ後の 0x417ab9 が同じまとまりの + 0x34 に 1 を足す
    // だからそれは、ちょうど「残機を使った回数」になる
    // 通しを終わらせるラウンドは数に入らない
    // 0x417aad が、もう残機の無いプレイヤーを、どちらの書き込みよりも前にゲームオーバーの道へ送るから
    // Match はここを通らない
    // 0x417a8e が 0x417b0f へ分岐し、0x417b22 がカウンタの先で合流する
    // だからこの数に意味があるのは、Story と Extra だけ
    // 0x41b08a が通しの始めにまとまり全体を 0 にし、ステージの切り替えもコンティニューも+ 0x34 には近づかない
    void THTrackerUpdate(const ScoreBundle& bundle)
    {
        // 花の列の下
        // 右側でいちばん上に置ける場所で、その上には 2P の得点と花そのものがある
        // Backspace メニューは反対の隅にあり、2 つは同時に出ていることがある
        ImGui::SetNextWindowSize({ 120.0f, 0.0f });
        ImGui::SetNextWindowPos({ 510.0f, 54.0f });
        ImGui::Begin("Tracker", nullptr,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav);

        ImGui::BeginTable("Tracker table", 2);
        ImGui::TableNextRow();

        ImGui::TableNextColumn();
        ImGui::TextUnformatted(S(TH_TRACKER_MISS));
        ImGui::TableNextColumn();
        ImGui::Text("%d", static_cast<int32_t>(bundle.misses));

        ImGui::EndTable();

        ImGui::End();
    }

    // リトライ
    // ゲームがステージとステージの間で自分でしている 2 つの呼び出しから作る
    // その組は 0x4313bd で、場面の仕組みがステージの切り替えで入る所
    // 半分ずつ、どちらもゲーム自身のもの: 0x41a827 はステージを出て、ゲーム場面の 2 つのノードを自分で 0x42c8c0 を使って登録から外す
    // 0x41b9d0 はそれを登録し直す
    // 同じ 2 つを呼ぶので、これはステージの切り替えの「まね」ではなく、ステージの切り替えそのものになる
    // 前の試みではノードの片方を手で外し、もう片方が、解放済みのメモリの上で描き続けた
    //
    // 仕掛けは、その 2 つの間にある
    // 入口は scene_left_by を読んで、ステージが「続き」なのか「最初から」なのかを決める
    // 終わったステージは 3 を残し、それはステージを先へ進める
    // メニューの決定は 2 を残し、それは進めない
    // つまりリトライとは、ゲーム自身のステージの切り替えの真ん中に 2 を入れたもの
    // そして armed を立てることだけが、メニューの決定がしていて、ここで自分でしなければならないこと
    void PracticeRetry()
    {
        PlayDecideSound();
        thRun.retrying = true;
        // ポーズメニューのどの出口もこれを 0 に戻すが、ここではどの出口も通らない
        // だから 0x434afc がするのと同じ形で、ここでポーズに返事をする
        // ただし、実際に取られたポーズに対してだけ
        // 永続 BGM はメニューが頼むポーズを飛ばす
        // 起きなかったポーズの再開を、音の管理に渡してはいけない
        *game::pause_state = 0;
        if (!thRun.pause_skipped)
            ResumeSound();
        LeaveScene();
        *game::scene_left_by = scene_left_confirm;
        thRun.armed = true;
        BuildScene();
        thRun.retrying = false;
    }

    // ------------------------------------------------------------------------------------
    // 常時掛けておくフックの中身
    // ------------------------------------------------------------------------------------

    // マップ選択とキャラ選択を止めるパッチ
    // 開始時メニューが出ている間、ゲームの側の選択を止めておく（下の PracticeMenuConfirm と PracticeMenuCancel の select_lock）
    PATCH_ST(th09_disable_map_select, site::disable_map_select, "C20400");
    PATCH_ST(th09_disable_char_select, site::disable_char_select, "90E9");

    // マップ選択（Match）とキャラ選択（Story ・Extra）の「決定」
    // 1 回目の決定は開始時メニューを開くだけで、ゲームの決定は飛ばす
    // そのとき true を返す
    // 2 回目の決定は設定を取り込み、ゲームの決定をそのまま通す
    // select_lock は、メニューが出ている間、ゲーム側の選択を止めておくパッチ
    bool PracticeMenuConfirm(HookCtx& select_lock, GameMode mode, const MainMenu& menu, int32_t character)
    {
        THGuiPrac& prac = THGuiPrac::singleton();
        if (!prac.IsClosed()) {
            select_lock.Disable();
            thRun.armed = true;
            prac.FillParam();
            prac.Close();
            return false;
        }
        PlayDecideSound();
        select_lock.Enable();
        prac.OnOpen(mode, menu.round_life, character);
        prac.Open();
        return true;
    }

    // 同じ 2 つの画面の「キャンセル」
    // 開始時メニューが出ていればそれを閉じるだけにして、ゲームのキャンセルは飛ばす
    // そのとき true を返す
    bool PracticeMenuCancel(HookCtx& select_lock)
    {
        THGuiPrac& prac = THGuiPrac::singleton();
        if (!prac.IsOpen())
            return false;
        select_lock.Disable();
        prac.Close();
        thPracParam.Reset();
        return true;
    }

    // 永続 BGM が握りつぶす頼みかどうか
    bool IsHeldBgmRequest(const SoundCall& frame)
    {
        switch (frame.return_address) {
        case bgm_return::stop_swap:
        case bgm_return::play:
        case bgm_return::pause:
            return true;
        case bgm_return::stop:
        case bgm_return::stop_keep:
            // 0x42fd30 は 9 か所から呼ばれるが、握るのはメッセージのスクリプトからの分だけ
            return frame.call_address == bgm_return::stop_from_script;
        default:
            // 「再開」はここに入る
            // わざと通している
            // もう鳴っている曲は「続けろ」と言われても困らないし、握ってしまうと、曲が本当に止まったポーズの最中にスイッチを入れたとき、止まったままになる
            return false;
        }
    }

    // 永続 BGM
    // 音の管理のただ 1 つの入口 0x43ee40 に、フックを 1 つだけ掛ける
    // ゲームの「鳴らす・止める・ポーズ・再開」はすべてここを通るので、どれを頼まれたのかは戻り先のアドレスで見分ける
    // TH08 と TH20 が使っている形で、その 2 つは中身に共有の ElBgmTest（thprac_games.h）を使う
    //
    // ElBgmTest そのものは、ここには合わない
    // ElBgmTest は「同じ BGM の番号が頼まれ続けている間」だけ曲を握り、違う番号が来た途端に放す
    // ところが TH09 は、ステージが開くときに違う番号を 3 つ続けて頼む
    // 0x41ab43 から 0、メッセージの命令 7 番から 18 と 15（実機の通しで測った）
    // ステージが始まり切る前に錠が外れるので、スイッチが何もしないことになる
    // だから握るのは、スイッチが入っている間に鳴っているもの、にした
    //
    // 握るときは true を返す
    // そのとき呼び出し元は、頼みを捨てて関数から戻らせる
    // リプレイの再生中も、スイッチが入っていれば握る
    // このスイッチを持つほかの作品の多く（TH08、TH10 から TH18、TH20）は再生中だけ消すが、TH09 では仕様の単純化のため分けない
    bool EverlastingBgmHolds(const SoundCall& frame)
    {
        return thSwitches.everlasting_bgm && IsHeldBgmRequest(frame);
    }

    // ポーズのたびに、そのポーズを永続 BGM が飛ばすのかを thRun.pause_skipped に記録する
    // 握るかどうかに関係なく、毎回記録する
    // リトライが知りたいのは「このポーズは取られたのか」で、スイッチはポーズメニューが出た後からでも入れられるから
    void RecordPauseSkipped(const SoundCall& frame)
    {
        if (frame.return_address == bgm_return::pause)
            thRun.pause_skipped = thSwitches.everlasting_bgm;
    }

    // ゲーム場面が片づけられるとき
    void THGameEnd()
    {
        // どういう経緯で来たにせよ、練習用のフックを先に外す
        // そのいくつかは esi や ecx の先の自機を読むが、片づけはその自機をこれから返してしまう
        // 次に組み立てられるものには、初期化がもう一度掛ける
        DisablePracHook();
        // リトライは同じ通しをもう一度始めるので、ここから下の後片付け（ウィンドウを閉じる、スイッチを戻す）はしない
        // たとえば永続 BGM は、リトライをまたいで鳴り続けるためのもの
        if (thRun.retrying)
            return;

        // Match の「再戦」は、マップ選択を通らずに同じ試合を組み直す
        // 開始時メニューから出た通しの再戦なら、次の初期化で同じ設定をもう一度当てる
        // それを、ここで覚えておく
        // 初期化が走る頃には、scene_left_by はもう読めない（組み直しを頼んだ直後に、0x43133a が上書きする）
        thRun.rematch = thRun.practice && *game::mode == GameMode::match
            && *game::scene_left_by == scene_left_rematch;

        TH09Tools::singleton().Close();
        THOverlay::singleton().Close();
        thRun.tools_allowed = false;
        thRun.overlay_allowed = false;
        thRun.practice = false;
        // 再戦では、スイッチを次の試合へそのまま持っていく
        // ウィンドウとフックは、ふつうの開始と同じ手順で初期化が戻す（本家で、ウィンドウもフックも残したまま再戦する形を試したら落ちた）
        if (thRun.rematch)
            return;

        // ランクの固定はパッチなので、スイッチを戻す前に外す
        if (thSwitches.rank_lock)
            th09_ranklock.Disable();
        thSwitches = {};
    }

    // 練習時メニューのウィンドウを、プレイヤーがいないサイドの半分に置く
    void PlaceToolsWindow(TH09Tools& tools)
    {
        tools.SetSizeRel(0.5f, 1.0f);
        if (IsCpu(p1) && !IsCpu(p2))
            tools.SetPosRel(0.0f, 0.0f);
        else if (IsCpu(p2) && !IsCpu(p1))
            tools.SetPosRel(0.5f, 0.0f);
        else
            tools.SetPosRel(0.25f, 0.0f);
    }

    // Match の初期化の終わり
    void THGameInit()
    {
        // 設定を当てるのは、開始時メニューで決定した直後の通し（armed）と、その再戦（rematch）
        const bool apply = (thRun.armed || thRun.rematch) && thPracParam.IsPractice();
        TH09Tools& tools = TH09Tools::singleton();
        // 練習時メニューのウィンドウは Match だけで開ける
        // Story と Extra は得点の付く通しなので、使えるのは Backspace メニューだけにしている
        // これは初期化のたびに決め直す
        // そうしないと、前の Match で開けたウィンドウが、次の通しでも開けたままになる
        thRun.tools_allowed = apply && *game::mode == GameMode::match;
        thRun.overlay_allowed = true;
        if (!thRun.tools_allowed)
            tools.Close();
        if (apply) {
            PracticeGameSet(thPracParam);
            EnablePracHook();
            thRun.practice = true;
        }
        // ウィンドウはここでは開かない
        // Backspace で頼まれて開く
        // それでも大きさと位置はいま決める
        // どちらのサイドが CPU か（CPU のポインタ）が分かるのが、この時点だから
        // 決めた大きさと位置は、ウィンドウが最初に開いたときに使われる
        if (thRun.tools_allowed)
            PlaceToolsWindow(tools);
        thRun.armed = false;
        thRun.rematch = false;
        THGuiPrac::singleton().Close();
    }

    void THGuiInit()
    {
        GameGuiInit(IMPL_WIN32_DX8, game::d3d_device, game::hwnd,
            Gui::INGAGME_INPUT_GEN2, game::input_reg1, game::input_reg2, 0,
            1.0f);
    }

    // 毎 frame の更新
    // フックは 0x42c700 の ret にあり、登録を歩き終えて、それが走っていたフレームも無くなった所
    // だからここからなら、場面を外して付け直しても、歩いている最中の足元でそれが起きることは無い
    void THUpdate()
    {
        // ポーズ中に R でリトライ
        // 1 人用の作品に何年も前からあるもの
        // キーは毎 frame 尋ねる
        // そうしないと、ポーズの間じゅう押し続けていたのが「新しく押した」と読まれてしまう
        // GUI の frame より前にする
        // ステージの組み立て直しは、その上に描いている途中ですることではない
        const bool retry = Gui::KeyboardInputUpdate('R') == 1;
        if (retry && thRun.practice && *game::pause_state)
            PracticeRetry();

        GameGuiBegin(IMPL_WIN32_DX8);

        TH09Tools& tools = TH09Tools::singleton();
        THOverlay& overlay = THOverlay::singleton();
        THGuiPrac& prac = THGuiPrac::singleton();
        // Backspace は、どのモードでもメニューを出す
        // Match がその中から行ける練習時メニューのウィンドウも、同じキーで閉じる
        // だから 1 回押せば、画面はいつも元に戻る
        if (thRun.overlay_allowed && Gui::GetChordPressed(hotkeys.backspace_menu)) {
            if (tools.IsOpen() || overlay.IsOpen()) {
                tools.Close();
                overlay.Close();
            } else {
                overlay.Open();
            }
        }
        tools.Update();
        overlay.Update();
        prac.Update();
        THGuiRep::singleton().Update();

        // 数はゲーム自身のものなので、通しが開始時メニューから出たかどうかに関係なく、そこにある
        // Match はわざと外した
        // 出せるのは「落としたラウンドの数」だけで、それはゲームがもう描いている花の列だから
        const ScoreBundle* const bundle = *game::p1_score_bundle;
        if (tracker_open && bundle && *game::mode != GameMode::match)
            THTrackerUpdate(*bundle);

        // 詳細設定のウィンドウの更新は、ほかのウィンドウが開いていても毎 frame する
        // だから「||」の右に置かず、先に呼んでおく
        const bool adv_opt_open = UpdateAdvOptWindow();
        GameGuiEnd(adv_opt_open || tools.IsOpen() || prac.IsOpen());
    }

    // 開始時メニューで選んだ相手を、ゲームの抽選に引かせる
    //
    // 0x415910 が引くのは、相手だけではなく行まるごと
    // 0x415b88 がそこから場所を、0x415b96 がキャラを取り、0x415bb7 が行そのものを 0x4a7e80 に残す
    // 0x41820d は、そこからラウンドの始まりのメッセージと、一緒に音楽も読む
    // だから動かすのは「キャラ」ではなく「引いた番号」でなければならない
    // そうしないと相手が、他人の場所に、他人の会話で出てくる
    //
    // 0x415b84 がその番号を使う所
    // ecx が、そのステージのために集めた行を、表にある順のまま引く
    // 表を同じように歩けば、頼まれた相手が何番目かが分かる
    // メニューが決めるのは通しの最初のステージだけで（armed がそれを言っている）、その後のステージはゲームのやり方で引かれる
    // 0x415910 の Match の側は 0x415ae0 で戻るので、Story と Extra のほかから、ここへは来ない
    void THPickRival(CONTEXT& context)
    {
        if (!ShouldApplyParam() || !IsPresent(thPracParam.rival))
            return;
        const std::optional<uint32_t> index = RivalPickIndex(*game::p1_character, *game::stage, thPracParam.rival);
        if (index)
            context.Ecx = *index;
    }

    // ステージの始まりの会話を飛ばすか
    // 飛ばすのは、開始時メニューから出た通しだけ
    bool SkipStageIntro()
    {
        return thRun.practice && thRun.stage_intro;
    }

    // ------------------------------------------------------------------------------------
    // 常時掛けておくフック
    // ------------------------------------------------------------------------------------

    // MainHookの構造体を定義
    HOOKSET_DEFINE(THMainHook)
        // Match だけ
        // マップ選択は画面 16 で、そこへ入れるのは Match のキャラ選択だけ
        // だから screen_id を見なくてもモードが分かる
        EHOOK_DY(th09_map_confirm, site::map_confirm, 1, {
            const MainMenu& menu = GameRef<MainMenu>(pCtx->Esi);
            if (PracticeMenuConfirm(th09_disable_map_select, GameMode::match, menu, no_character))
                pCtx->Eip = site::map_select_leave;
        })
        EHOOK_DY(th09_map_select_cancel, site::map_select_cancel, 1, {
            if (PracticeMenuCancel(th09_disable_map_select))
                pCtx->Eip = site::map_select_leave;
        })
        // マップ選択はステージを書く所まで行かないので、ここで運ぶのはラウンドだけ
        EHOOK_DY(th09_prac_stage, site::prac_stage, 6, {
            if (ShouldApplyParam())
                PracticeStageSet(thPracParam);
        })
        // Story と Extra は、代わりにキャラ選択で決める
        // Match はここに入らない
        EHOOK_DY(th09_char_confirm, site::char_confirm, 2, {
            const MainMenu& menu = GameRef<MainMenu>(pCtx->Esi);
            const GameMode mode = menu.screen_id == menu_screen_extra ? GameMode::extra : GameMode::story;
            // カーソルの下のキャラ
            // 0x4255ab が読むのと同じ読み方
            const int32_t character = game::char_ids[menu.cursor];
            if (PracticeMenuConfirm(th09_disable_char_select, mode, menu, character))
                pCtx->Eip = site::char_select_leave;
        })
        EHOOK_DY(th09_char_select_cancel, site::char_select_cancel, 2, {
            if (PracticeMenuCancel(th09_disable_char_select))
                pCtx->Eip = site::char_select_leave;
        })
        EHOOK_DY(th09_prac_stage_charsel, site::prac_stage_charsel, 6, {
            if (ShouldApplyParam())
                PracticeStageSet(thPracParam);
        })
        // リプレイの一覧
        // ほかの作品がフックを掛けるのと同じ 3 つの場面
        // 3 つとも、一覧を持つメニューの上で動く
        //
        // 一覧に入る
        // 0x426bd8 が、入る途中の「副状態もアニメーションの段も 0」の 1 frame に、リプレイ再生中の bit（0x4a7ec4 の bit 3）を下ろす
        EHOOK_DY(th09_rep_menu_1, site::rep_menu_enter, 7, {
            THGuiRep::singleton().OnMenuEvent(RepMenuEvent::entered);
        })
        // 1 本を選ぶ
        // この 1 つ前の命令が、カーソルのあったマスを rep_selected に書く
        // その 1 つ後ろに立っているので、CheckReplay はレジスタからではなく、メニューから読み戻せる
        // 空のマスはここへ来ない
        // カーソルが 0x426ba5 で自分から飛び越える
        EHOOK_DY(th09_rep_menu_2, site::rep_menu_select, 6, {
            THGuiRep::singleton().OnMenuEvent(RepMenuEvent::selected);
        })
        // 再生を始める
        // パスが 0x4a7ed5 へコピーされた直後で、リプレイ再生中の bit が立つ所
        EHOOK_DY(th09_rep_menu_3, site::rep_menu_start, 7, {
            THGuiRep::singleton().OnMenuEvent(RepMenuEvent::started);
        })
        // 最初のステージ以外から始めた通しは、遊んだステージだけを持つリプレイを残す
        // ヘッダが持つ 10 個ずつの表 4 つ（+0x20 / +0x48 / +0x70 / +0x98）は、1 つだけが埋まり、残りは 0 になる
        // ステージ 9 だけのリプレイなら、どの表も 0, 0, 0, 0, 0, 0, 0, 0, 0x1ec, 0 と読める
        //
        // 読み込みは、「この通しがもう会った相手」に印を付けるために、表を先頭から歩く
        // 0x4208d5 から 0x4208f5 が、これから始めるステージより前のすべての i について [replay + 0x48 + 4i] を見る
        // ここではそのどれもが 0 で、0x4208e6 はそれを通して 1 バイトを読む
        // ファイルは何も壊れていない
        // ゲームが「通しの途中から始まるリプレイ」を渡されたことが無いだけで、それを作れるのは開始時メニューだけ
        //
        // 遊んでいないステージでは誰にも会っていないので、その要素を飛ばす
        // 残るのは、ループ自身の後始末から印付けを抜いたもの: 0x4208ea が要素を 1 つ進め、0x4208ed が数を 1 つ減らし、0x4208f5 が、残りがある間もう 1 周する
        EHOOK_DY(th09_rep_missing_stage, site::rep_missing_stage, 4, {
            if (pCtx->Edx != 0)
                return;
            pCtx->Eax += sizeof(uint32_t);
            pCtx->Ecx -= 1;
            pCtx->Eip = pCtx->Ecx != 0 ? site::rep_missing_stage_next : site::rep_missing_stage_done;
        })
        // このファイルの機能を入れた通しが、リプレイに残さなければならない印
        // CONTRIBUTING が求めていること
        // 0x420c60 が保存で、ここはその終わり、CloseHandle の 1 命令後ろ
        // ここへ来る道は、0x4210c1 の CreateFileA が成功した場合しか無い（失敗は、両方を飛び越えて 0x42112b へ行く）
        // 関数の入口は使えない
        // そこでは、これから書くファイルがまだ無く、ReplaySaveParam は何も開けずに、黙ってそう言うだけになる
        EHOOK_DY(th09_save_replay, site::save_replay, 1, {
            const char* const rep_name = GameRef<const char*>(pCtx->Ebp - save_replay_path_slot);
            if (thPracParam.IsPractice())
                THSaveReplay(rep_name);
        })
        EHOOK_DY(th09_update, site::update, 1, {
            THUpdate();
        })
        EHOOK_DY(th09_render, site::render, 5, {
            GameGuiRender(IMPL_WIN32_DX8);
        })
        // 会話はスクリプトで動く
        // 命令の 1 つ 1 つが「実行される frame」を持ち、[msg + 0x1d40] の時計と比べられる
        // 0x416590 が tick ごとに 1 回それを歩く: 0x416602 が「いまの命令はもう時間か」を尋ね、0x4170b4 の分岐表がそれを実行し、0x416ee2 が次の命令について同じことを尋ね、答えが「はい」の間 0x416610 へ戻る
        // Ctrl を押していても、時計が次の命令まで引っ張られるだけ
        // だから Ctrl は会話を「早送り」するが、「飛ばし」はしない
        // どちらにしても 1 frame に 1 命令
        // この 2 つの問いに両方「はい」と答えると、スクリプトは終わりまで一気に走る
        // 終わりは 0x417043 の命令 0 番で、[msg + 0x08] に -1 を入れて止まる
        // 命令を指すポインタは 0x416ece で毎周進むので、そこへ着かないことは無い
        // その間は何も描かれない
        // どれも 1 frame も使わないから
        // スクリプトが会話のほかにすることは、そのまま起きる
        // 大事なのは音楽で、ステージの BGM が始まるのは 0x416d98
        //
        // 0x416ce8 はキーを待つ所で、時計をいくら進めても越えられない
        // だから、Ctrl の bit が立っていれば通ったはずの分岐を通らせる
        // 残りの 2 つは、描いて tick を終える塊の中にある同じ bit
        // どれも [msg + 0x1d6c]（「ここは飛ばしてよい」の旗）の後ろにあるので、ゲームが飛ばさせない区間は、ここでも飛ばさない
        //
        // これをするのは、開始時メニューから出た通しだけ
        EHOOK_DY(th09_skip_dialogue_due_1, site::dialogue_due_1, 2, {
            if (SkipStageIntro())
                pCtx->Eax = 1;
        })
        EHOOK_DY(th09_skip_dialogue_due_2, site::dialogue_due_2, 2, {
            if (SkipStageIntro())
                pCtx->Eax = 1;
        })
        EHOOK_DY(th09_skip_dialogue_1, site::dialogue_skip_1, 5, {
            if (SkipStageIntro())
                pCtx->Eip = site::dialogue_skip_1_to;
        })
        EHOOK_DY(th09_skip_dialogue_2, site::dialogue_skip_2, 5, {
            if (SkipStageIntro())
                pCtx->Eip = site::dialogue_skip_2_to;
        })
        EHOOK_DY(th09_skip_dialogue_3, site::dialogue_skip_3, 5, {
            if (SkipStageIntro())
                pCtx->Eip = site::dialogue_skip_3_to;
        })
        EHOOK_DY(th09_skip_dialogue_4, site::dialogue_skip_4, 5, {
            if (SkipStageIntro())
                pCtx->Eip = site::dialogue_skip_4_to;
        })
        EHOOK_DY(th09_prac_rival, site::prac_rival, 4, {
            THPickRival(*pCtx);
        })
        EHOOK_DY(th09_msg_stage_intro, site::msg_stage_intro, 5, {
            thRun.stage_intro = true;
        })
        EHOOK_DY(th09_msg_round_result_1, site::msg_round_result_1, 5, {
            thRun.stage_intro = false;
        })
        EHOOK_DY(th09_msg_round_result_2, site::msg_round_result_2, 5, {
            thRun.stage_intro = false;
        })
        EHOOK_DY(th09_msg_round_result_3, site::msg_round_result_3, 5, {
            thRun.stage_intro = false;
        })
        EHOOK_DY(th09_everlasting_bgm, site::sound_entry, 1, {
            const SoundCall& frame = GameRef<const SoundCall>(pCtx->Esp);
            RecordPauseSkipped(frame);
            if (!EverlastingBgmHolds(frame))
                return;
            // 頼みを捨てて、0 を返して戻る
            // 引数 3 つは、この関数が自分で片づける決まり
            ReturnFromFunction(*pCtx, sound_entry_stack_args);
            pCtx->Eax = 0;
        })
        EHOOK_DY(th09_game_end, site::game_end, 1, {
            THGameEnd();
        })
        EHOOK_DY(th09_game_init, site::game_init, 1, {
            THGameInit();
        })
        EHOOK_DY(th09_gui_reinit, site::gui_reinit, 2, {
            THGuiInit();
        })
    HOOKSET_ENDDEF()

    // ------------------------------------------------------------------------------------
    // 起動時に掛けるフック
    // ------------------------------------------------------------------------------------

    __declspec(noinline) void THGuiCreate()
    {
        if (ImGui::GetCurrentContext())
            return;
        THGuiInit();

        SetDpadHook(site::dpad, 3);

        // ウィンドウのうち 4 つは、ここで作る
        // 詳細設定のウィンドウ（THAdvOptWnd）だけは、最初に UpdateAdvOptWindow が呼ばれたとき（毎フレームの THUpdate の中）に作られる
        THGuiPrac::singleton();
        THGuiRep::singleton();
        TH09Tools::singleton();
        THOverlay::singleton();

        // 常時掛けておくフックを掛ける
        // パッチ 3 本は、ここでは用意（Setup）だけをする
        // 書き換えるのは、Enable / Toggle されたとき
        EnableAllHooks(THMainHook);
        th09_disable_map_select.Setup();
        th09_disable_char_select.Setup();
        th09_ranklock.Setup();

        thPracParam.Reset();
    }

    // TH09InitReal が起動時に 1 回掛け、外さない
    // 中の 2 つ（th09_gui_init_1 / 2）だけは、1 回走ったら self->Disable() で自分を外す
    // 残りの 2 つ（多重起動の検査を飛ばすパッチと、リプレイ保存の直し）は、ゲームが終わるまで効いている
    // ※ InitHook のフックの並び（HookCtx の配列）を定義
    HOOKSET_DEFINE(THInitHook)
        EHOOK_DY(th09_gui_init_1, site::gui_init_1, 2, {
            THGuiCreate();
            self->Disable();
        })
        EHOOK_DY(th09_gui_init_2, site::gui_init_2, 6, {
            THGuiCreate();
            self->Disable();
        })
        // 0x42d928 の jne（75）を jmp（EB）に変える
        // 「もう起動している」かどうかを見ずに、いつも起動を続ける側へ飛ぶ
        PATCH_DY(th09_disable_mutex, site::disable_mutex, "EB")
        // 長い試合のリプレイを保存すると落ちるのを直す
        //
        // 保存の関数は、まず書き出しに要る大きさを見積もる（0x420ca0 からのループ）
        // ステージごとに、フレームに置いたヘッダのコピーの「そのステージのデータの場所」が 0 でなければ、そのステージの分を足していく
        // ところが、本物のヘッダをそこへコピーするのは見積もりの後（0x420ceb）
        // だからループが読むのは、スタックにたまたま残っていた値になる
        // 0 が残っていればステージが数えられず、確保が足りないまま、長い試合では確保の外へ書いてしまう
        //
        // ここは見積もりの直前
        // ループが読む 10 個だけを、本物のヘッダから先にコピーしておく
        // edi は関数の this で、0x420c6a で入ってから 0x420ce2 まで変わらない
        //
        // 本家は、同じ命令の 1 バイト（0x420c92）を書き換えて、見積もりの余裕を 64 KB から 512 KB に広げている（th09_replay_save_crash_fix。2013 年の wz520 のパッチ）
        // 余裕が増えるだけなので、十分に長い試合なら同じことが起きる
        // 原因の側を直したので、そちらは外した
        EHOOK_DY(th09_replay_save_estimate_fix, site::replay_save_estimate, 5, {
            const ReplayHeader* const header = GameRef<ReplayManager>(pCtx->Edi).header;
            if (!header)
                return;
            GameRef<ReplayHeader>(pCtx->Ebp - save_replay_header_slot).stage_data = header->stage_data;
        })
    HOOKSET_ENDDEF()
} // 無名の名前空間
} // namespace TH09

void TH09InitReal()
{
    EnableAllHooks(TH09::THInitHook);
}
