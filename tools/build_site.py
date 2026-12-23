# Run: python3 tools/build_site.py
# Builds docs/index.html (English) and docs/ja/index.html (Japanese) for GitHub Pages.
import json, html, os
BASE="https://mackie1985.github.io/SKUNK/"
REPO="https://github.com/mackie1985/SKUNK"
DL=REPO+"/releases/latest/download/"
AMPS=[ # id, name, en, ja, controls
 ("tweed57","Tweed 57","Late-50s American tweed: breaks up early into a fat, compressed overdrive, after a 5E3 tweed Deluxe. Comes with its own tweed 1x12.","5E3 ツイード Deluxe を元にした50年代後半のツイードサウンド。早めに歪み始め、太く潰れたオーバードライブに。専用のツイード 1x12 付き。"),
 ("black65","Black 65","Sparkling 1960s American clean with spring reverb and optical tremolo, after a '65 blackface Deluxe Reverb.","1965年のブラックフェイス Deluxe Reverb を元にした、きらびやかな60年代アメリカン・クリーン。スプリングリバーブとオプティカル・トレモロ付き。"),
 ("chime30","Chime 30","Class-A EL84 chime and edge-of-breakup grit, after an AC30 with Top Boost.","AC30（トップブースト）を元にした、EL84 のクラスAらしい鈴鳴りと、歪む寸前のザラつき。"),
 ("super59","Super 59","Classic British 100W crunch with jumpable channels, after a 1959 Super Lead \"plexi\".","1959年の Super Lead「プレキシ」を元にした、チャンネルをジャンパー接続できる英国100Wクランチ。"),
 ("superbass70","Super 92 70's","The plexi's bass sibling: fatter lows, a smoother top and more headroom, after the 70s 1992 Super Bass.","70年代の 1992 Super Bass を元にした、プレキシのベース版。低音が太く高音はなめらかで、歪み始めに余裕があります。"),
 ("crystal120","Crystal 120","Glassy solid-state clean with true stereo chorus, vibrato and spring reverb, in the style of the JC-120.","JC-120 スタイルの、透明感のあるソリッドステート・クリーン。ステレオコーラス、ビブラート、スプリングリバーブ付き。"),
 ("lead2203","Lead 22/03","The 1980s rock sound: a cold-clipper preamp and master volume, after a JCM800 2203.","JCM800 2203 を元にした80年代ロックの音。コールドクリッパーのプリアンプとマスターボリューム。"),
 ("superbass80","Super 92 80's","The JCM800-era Super Bass: one channel, no master volume, a swept middle and a slope control. Punchy and modern.","JCM800 期の 1992 Super Bass。1チャンネルでマスターボリュームなし、ミッド周波数を動かせる MIDDLE と SLOPE つまみ付き。パンチのある音です。"),
 ("calicplus","Cali C+","A tight, singing cascaded lead with the five-band graphic EQ (as sliders, Out / In / Auto) and spring reverb, after the Mark IIC+. Comes with its own 1x12 combo cabinet.","Mark IIC+ を元にした、締まって歌うカスケードリード。5バンドのグラフィックEQ（スライダー、Out / In / Auto）とスプリングリバーブ付き。専用の 1x12 コンボキャビ付き。"),
 ("silver2555","Silver 25/55","Diode-clipped lead channel with 100W/50W modes, after the 1987 Silver Jubilee 2555.","1987年の Silver Jubilee 2555 を元にした、ダイオードクリップのリードチャンネル。100W/50W 切り替え付き。"),
 ("hot100","Hot 100","Smooth, saturated high gain with clean, crunch and overdrive channels, after the SLO-100.","SLO-100 を元にした、なめらかで濃いハイゲイン。クリーン／クランチ／オーバードライブの3チャンネル。"),
 ("rackmp","Rack MP","The late-80s rack sound: clean tube, distortion tube and solid-state voicings, programmed with LED readouts and keys, after the A/DA MP-1 into a tube power amp.","A/DA MP-1＋真空管パワーアンプを元にした80年代後半のラックサウンド。クリーン真空管／歪み真空管／ソリッドステートの3ボイシングを、LED表示とキーで設定します。"),
 ("dual100","Dual 100","Modern high gain with vintage/modern modes and a diode or tube rectifier, after an early-90s Dual Rectifier.","90年代初期の Dual Rectifier を元にした、モダンなハイゲイン。ヴィンテージ／モダン切り替えと、ダイオード／真空管整流の切り替え付き。"),
 ("block120","Block 120","Tight, aggressive early-90s American high gain after the 5150: rhythm and lead channels with their own pre and post gain, resonance and presence.","5150 を元にした、90年代初めのアメリカン・ハイゲイン。タイトで攻撃的な音で、リズムとリードの2チャンネルにそれぞれプリ／ポストゲイン、レゾナンスとプレゼンス付き。"),
 ("citrus50","Citrus 50","A big warm clean and thick, saturated mids without fizz, with reverb, after the Rockerverb 50. Comes with its own birch 4x12.","Rockerverb 50 を元にした、大きく温かいクリーンと、ジリジリしない太い中音域の歪み。リバーブ付き。専用のバーチ合板 4x12 付き。"),
 ("brown100","Brown 100","The late-70s brown sound of a hot-rodded plexi, built the modern way: a cascaded preamp with SAT and TIGHT switches, a HOT mode with one more gain stage, a master volume, PRESENCE and DENSITY, after the BE-100.","BE-100 を元にした、改造プレキシの「ブラウンサウンド」を今のやり方で組んだ音。カスケード接続のプリアンプに SAT と TIGHT スイッチ、さらに1段増える HOT モード、マスターボリューム、PRESENCE と DENSITY 付き。"),
 ("bass300","Bass 300","The classic rock bass sound: a 300W tube bass head with 5-way midrange and ultra lo / ultra hi, after the SVT. Comes with an 8x10 cabinet.","SVT を元にした、ロックベースの定番サウンド。300W の真空管ベースヘッドで、5段階のミッド周波数とウルトラ・ロー／ハイ付き。8x10 キャビネットも搭載。"),
 ("bass800","Bass 800","Punchy, bright solid-state bass with the famous growl, voicing filters and a 4-band EQ, after the 800RB. Comes with a 4x10 + horn cabinet.","800RB を元にした、パンチがあって明るいソリッドステートのベースアンプ。BOOST で出るおなじみの唸り、ボイシングフィルター、4バンドEQ。4x10＋ホーンのキャビネットも搭載。"),
 ("rackdi","Rack DI","A rackmount bass preamp / DI with tube amp emulation, blend and active 3-band EQ, after the SansAmp RBI. Straight to the desk, no cabinet needed.","SansAmp RBI を元にした、ラック型のベース用プリアンプ／DI。真空管アンプのエミュレーション、ブレンド、アクティブ3バンドEQ付きで、キャビなしで直接ミキサーへ。"),
]
T={
"en":dict(lang="en",path="",title="SKUNK – Free Guitar Amp Simulator (VST3 / AU / Standalone) · Open Source",
 desc="SKUNK is a free, open-source guitar amp simulator plug-in and standalone app for macOS, Windows and Linux: fourteen guitar amps, four bass amps and a bass preamp / DI (tube and solid-state), stomp boxes, cabinets, IR loader, noise gate and tuner.",
 h1="Free guitar amp simulator", sub="Nineteen classic amp sounds (including bass), stomp boxes, cabinets, an IR loader and a tuner. VST3, AU and standalone for macOS, Windows and Linux. Free and open source.",
 dlmac="Download for macOS", dlwin="Download for Windows", dllin="Download for Linux", dlnote="macOS 11+ (Apple Silicon & Intel) · Windows 10/11 64-bit · Linux x86-64 · No account, no license key",
 allrel="All releases & source code", amps_h="Nineteen amps", amps_p="From sparkling cleans to modern high gain. Each model follows the circuit of the amp it is named after, with the controls you expect.",
 feat_h="Everything you need to plug in and play",
 feats=[("Real amp circuits","Tone stacks from real component values, tube gain stages, power tubes driving a moving speaker, physically modelled spring reverb and 4× oversampling."),("Cabinets & mic placement","Built-in 1x12 (blackface, tweed, Californian combo), 2x12 (open and closed) and 4x12 (Vintage, Old Green, Standard, Birch) guitar cabinets and 8x10, 4x12, 4x10 + horn, 1x15 and 1x18 bass cabinets with two movable mics (dynamic, ribbon, condenser) whose sound is calculated from a model of the speaker cone, or load your own impulse responses (WAV)."),("Tuner","Accurate chromatic tuner on its own page, with mute."),("Noise gate & limiter","Gate with activity LED, output limiter, clip indicators on input and output."),("NAM captures","Load any Neural Amp Modeler (.nam) capture of a real amp, pedal or rig, with input, EQ and output controls."),("Stomp boxes","Up to 16 pedals in front of the amp (four at a time on screen; drag to reorder). Dynamics: Dyna Comp-style and 1176-style compressors, NS-2-style noise suppressor. Drive: Rangemaster-style treble booster, EP-style boost, DOD 250-style, TS-style, SD-1-style, BD-2-style and Klon-style overdrives, DS-1-style, RAT-style and HM-2-style distortion, Big Muff-style and Fuzz Face-style fuzz. Filter / EQ: Cry Baby-style wah, Mu-Tron-style envelope filter, GE-7-style graphic EQ. Modulation: CE-2-style chorus, BF-2-style and M117-style flangers, Phase 90-style phaser, Uni-Vibe-style vibe, TR-2-style tremolo. Bass: SansAmp Bass Driver-style and B7K-style. Pitch: OC-2-style octaver and an intelligent harmonizer for twin-guitar solos. Delay: DM-2-style and Carbon Copy-style analog delays."),("Presets","Save your own sounds; SKUNK reopens the last preset you used."),("Plug-in & standalone","VST3 and AU plug-ins for your DAW, AAX for Pro Tools, plus a standalone app with ASIO support on Windows.")],
 inst_h="Install", inst=[("macOS","Open the .pkg. The first time, right-click it and choose <b>Open</b> (SKUNK is not notarized by Apple yet). Allow microphone access so the standalone app can hear your guitar."),("Windows","Run the installer. If SmartScreen warns about an unknown publisher, click <b>More info → Run anyway</b>."),("Linux","Unpack the .tar.gz and run <code>./install.sh</code>.")],
 faq_h="FAQ", faq=[("Is SKUNK really free?","Yes. SKUNK is free software under the GNU AGPLv3. There is no paid version, no account and no license key."),("Which DAWs does it work with?","Any host that loads VST3 plug-ins (Cubase, Reaper, Studio One, Ableton Live, Bitwig, FL Studio…) and, on macOS, Audio Unit hosts such as Logic Pro and GarageBand. For Pro Tools there is a signed AAX version (macOS / Windows): download SKUNK-AAX-macOS.zip or SKUNK-AAX-Windows.zip from the releases page and copy SKUNK.aaxplugin into the Avid Plug-Ins folder."),("Do I need an audio interface?","For playing live, yes: plug your guitar into the instrument (Hi-Z) input of an audio interface and select it in SKUNK's audio settings."),("Who made SKUNK?","mackie1985, a guitarist who didn't write a single line of code: every line was written by Claude (Anthropic), while he ordered features and tested every build by ear.")],
 foot_tm="Amp makers' names are trademarks of their respective owners and are used only to describe the sounds SKUNK is designed to resemble. SKUNK is not affiliated with or endorsed by any of them.",
 sign="Code signing policy", lic="Licence (AGPLv3)", other="日本語", otherhref="ja/", shots_h="Screenshots", tuner="Tuner", sl_pause="Pause slideshow", sl_play="Play slideshow", sl_label="SKUNK amps"),
"ja":dict(lang="ja",path="ja/",title="SKUNK – 無料のギターアンプシミュレーター（VST3 / AU / スタンドアロン）｜オープンソース",
 desc="SKUNK は Mac・Windows・Linux で使える無料・オープンソースのギターアンプシミュレーター。ギターアンプ14台とベースアンプ4台・ベース用プリアンプ（真空管・ソリッドステート）、エフェクター、キャビネット、IR読み込み、ノイズゲート、チューナーを搭載。VST3 / AU / スタンドアロン。",
 h1="無料のギターアンプシミュレーター", sub="名機をモデルにしたアンプ19台（ベース用を含む）、エフェクター、キャビネット、IR読み込み、チューナー。VST3・AU・スタンドアロンで、Mac・Windows・Linux に対応。無料・オープンソース。",
 dlmac="Mac 版をダウンロード", dlwin="Windows 版をダウンロード", dllin="Linux 版をダウンロード", dlnote="macOS 11 以降（Apple Silicon / Intel）・Windows 10/11 64bit・Linux x86-64・アカウント登録やライセンスキーは不要",
 allrel="すべてのリリースとソースコード", amps_h="19台のアンプ", amps_p="きらびやかなクリーンから現代的なハイゲインまで。それぞれ元になったアンプの回路を再現し、おなじみのつまみで操作できます。",
 feat_h="つないですぐ弾けるための機能",
 feats=[("実機の回路を再現","実際の部品の値から作ったトーン回路、真空管らしい増幅段、動くスピーカーを駆動するパワー管、物理モデルのスプリングリバーブ、4倍オーバーサンプリング。"),("キャビネットとマイク","ギター用の 1x12（ブラックフェイス・ツイード・カリフォルニアンコンボ）・2x12（オープンバック・クローズドバック）・4x12（Vintage・Old Green・Standard・Birch）と、ベース用の 8x10・4x12・4x10＋ホーン・1x15・1x18 のキャビネットを内蔵。マイク2本（ダイナミック／リボン／コンデンサー）の位置と距離を動かせ、その音はスピーカーのコーンのモデルから計算します。手持ちの IR（WAV）も読み込めます。"),("チューナー","専用ページの高精度クロマチックチューナー。ミュート付き。"),("ノイズゲートとリミッター","動作がわかる LED 付きのゲート、出力リミッター、入出力のクリップ表示。"),("NAM キャプチャー","Neural Amp Modeler の .nam ファイル（実機のアンプやペダル、システムを AI で取り込んだモデル）を読み込めます。入力・EQ・出力つき。"),("エフェクター","アンプの前に最大16台（画面には4台ずつ、ドラッグで並べ替え）。ダイナミクス：ダイナコンプ系・1176系コンプ、NS-2系ノイズサプレッサー。歪み：レンジマスター系トレブルブースター、EP系ブースター、DOD 250系、TS系・SD-1系・BD-2系・クロン系オーバードライブ、DS-1系・RAT系・HM-2系ディストーション、ビッグマフ系・ファズフェイス系ファズ。フィルター／EQ：クライベイビー系ワウ、ミュートロン系エンベロープフィルター、GE-7系グラフィックEQ。モジュレーション：CE-2系コーラス、BF-2系・M117系フランジャー、フェイズ90系フェイザー、ユニバイブ系、TR-2系トレモロ。ベース：サンズアンプ・ベースドライバー系、B7K系。ピッチ：OC-2系オクターバー、ツインギターのソロ用ハーモナイザー。ディレイ：DM-2系・カーボンコピー系アナログディレイ。"),("プリセット","自分の音を保存でき、次回は最後に使ったプリセットで起動します。"),("プラグインとアプリ","DAW 用の VST3・AU プラグイン、Pro Tools 用の AAX、単体で動くアプリ（Windows は ASIO 対応）。")],
 inst_h="インストール", inst=[("Mac","ダウンロードした .pkg を開きます。初回だけ、右クリック →「開く」を選んでください（Apple の公証をまだ受けていないため）。アプリ版はマイクの使用を許可すると、ギターの音が入ります。"),("Windows","インストーラーを実行します。「Windows によって PC が保護されました」と出たら「詳細情報」→「実行」を押してください。"),("Linux",".tar.gz を展開して <code>./install.sh</code> を実行します。")],
 faq_h="よくある質問", faq=[("本当に無料ですか？","はい。SKUNK は GNU AGPLv3 の自由なソフトウェアです。有料版、アカウント登録、ライセンスキーはありません。"),("どの DAW で使えますか？","VST3 プラグインが使える DAW（Cubase、Reaper、Studio One、Ableton Live、Bitwig、FL Studio など）と、Mac では Logic Pro や GarageBand などの AU 対応ソフトで使えます。Pro Tools 用には署名済みの AAX 版（Mac / Windows）があります。リリースページから SKUNK-AAX-macOS.zip または SKUNK-AAX-Windows.zip をダウンロードし、SKUNK.aaxplugin を Avid の Plug-Ins フォルダにコピーしてください。"),("オーディオインターフェースは必要ですか？","弾きながら使うなら必要です。ギターをインターフェースの楽器用入力（Hi-Z）につないで、SKUNK のオーディオ設定で選んでください。"),("誰が作ったのですか？","ギタリストの mackie1985 です。ただしコードは1行も書いていません。機能の注文と、全ビルドを弾いて確かめるテストだけを繰り返し、コードはすべて Claude（Anthropic）が書きました。")],
 foot_tm="アンプメーカー名は各社の商標で、SKUNK が目指した音を説明するためだけに使っています。SKUNK はそれらのメーカーと関係がなく、承認も受けていません。",
 sign="コード署名ポリシー", lic="ライセンス（AGPLv3）", other="English", otherhref="../", shots_h="スクリーンショット", tuner="チューナー", sl_pause="スライドを一時停止", sl_play="スライドを再生", sl_label="SKUNK のアンプ"),
}
BASS={"superbass70","superbass80","bass300","bass800","rackdi"}
PEDALS=[ # category en, ja, [(name, after)]
 ("Dynamics","ダイナミクス",[("Squeeze","Dyna Comp"),("FET 76","1176"),("White Hush","NS-2")]),
 ("Drive","歪み",[("Copper Treble","Rangemaster"),("Silver Boost","EP Booster"),("Grey 250","DOD 250"),("Green 808","TS-808"),("Yellow One","SD-1"),("Blue Drive","BD-2"),("Gold Horse","Klon"),("Orange One","DS-1"),("Rodent","RAT"),("Heavy Two","HM-2"),("Big Pi","Big Muff"),("Round Fuzz","Fuzz Face")]),
 ("Filter / EQ","フィルター／EQ",[("Black Wah","Cry Baby"),("Chrome Filter","Mu-Tron III"),("White Seven","GE-7")]),
 ("Modulation","モジュレーション",[("Aqua Chorus","CE-2"),("Purple Flange","BF-2"),("Night Flange","M117"),("Orange Phase","Phase 90"),("Swirl Vibe","Uni-Vibe"),("Mint Trem","TR-2")]),
 ("Bass","ベース",[("Steel Bass","Bass Driver"),("Dark 7","B7K")]),
 ("Pitch","ピッチ",[("Blue Octave","OC-2"),("Ivory Harmony","harmonizer")]),
 ("Delay","ディレイ",[("Pink Echo","DM-2"),("Moss Echo","Carbon Copy")]),
]
NPED=sum(len(p) for _,_,p in PEDALS)
X={
"en":dict(
 nav_feat="Features", nav_faq="FAQ", get="Download",
 badges=["Free","Open source (AGPLv3)","No account or licence key","VST3 · AU · AAX · Standalone","macOS · Windows · Linux"],
 aax="AAX for Pro Tools:", aax_mac="macOS", aax_win="Windows",
 stats=[("19","amps"),(str(NPED),"pedals"),("15","cabinets"),("NAM","captures"),("IR","loader")],
 f_all="All", f_gtr="Guitar", f_bass="Bass", t_gtr="Guitar", t_bass="Bass", zoom="Enlarge", close="Close",
 nam_t="NAM Capture", nam_p="The twentieth slot: load any Neural Amp Modeler capture of a real amp, pedal or rig.",
 rows_h="A whole rig in one plug-in", rows_p="Pedals, amp, cabinet and tuner, each on its own page: switch with STOMP, AMP, CAB and TUNER at the top of the window.",
 stomp_t="Stomp boxes", stomp_p="Build a pedal board of up to 16 pedals in front of the amp. Four are on screen at a time; drag a pedal to move it, and use the same pedal twice if you like. The pedal menu lists just the categories (drive, modulation, delay…); each one opens its pedals to the right.",
 room_t="Room", room_p="New in 2.2: put the cabinet in a room. Choose a vocal booth, bedroom, live room, garage or hall, then drag the cabinet and a stereo pair of room mics around the floor; in a corner the low end builds up, as in a real room. The room is calculated rather than sampled, so it changes smoothly as you move things, and it is off until you switch it on.",
 cab_t="Cabinets & mic placement", tun_t="Tuner", tun_p="A chromatic tuner on its own page, accurate to about 1 cent, drop tunings included. A4 = 420–460 Hz, with an optional mute while you tune.",
 ped_h=f"{NPED} pedals", ped_p="Each one modelled after a classic box. The names are SKUNK's; the classic it follows is shown under each.", ped_style="style",
 more_h="And everything else",
 extra=[("Auto Gain","Click AUTO ON and play for a few seconds: SKUNK sets the input level for your guitar and interface, so amps aren't too clean or too fuzzy."),("Dual Mono","On a stereo track, left and right each run through their own pedals, amp and cabinet: double-tracked takes stay separate and wide."),("English & 日本語","The plug-in itself speaks English or Japanese. Resize the window from 60 to 200%.")],
 aax_t="Pro Tools (AAX)", aax_i="Download the AAX zip for macOS or Windows and copy <b>SKUNK.aaxplugin</b> into the Avid <b>Plug-Ins</b> folder.",
 cta_h="Plug in and play. It's free.", cta_p="No account, no licence key, no paid version.",
 sup_h="Help SKUNK grow", sup=[("☕ Buy Me a Coffee","https://buymeacoffee.com/studiodoreddo"),("Discussions","https://github.com/mackie1985/SKUNK/discussions"),("Report a bug","https://github.com/mackie1985/SKUNK/issues/new/choose")],
),
"ja":dict(
 nav_feat="機能", nav_faq="よくある質問", get="ダウンロード",
 badges=["無料","オープンソース（AGPLv3）","アカウント・ライセンスキー不要","VST3・AU・AAX・スタンドアロン","Mac・Windows・Linux"],
 aax="Pro Tools 用 AAX：", aax_mac="Mac", aax_win="Windows",
 stats=[("19","アンプ"),(str(NPED),"エフェクター"),("15","キャビネット"),("NAM","キャプチャー"),("IR","読み込み")],
 f_all="すべて", f_gtr="ギター", f_bass="ベース", t_gtr="ギター", t_bass="ベース", zoom="拡大", close="閉じる",
 nam_t="NAM Capture", nam_p="20台目の枠。実機のアンプやペダル、システムを取り込んだ Neural Amp Modeler のファイルを読み込めます。",
 rows_h="プラグイン1つで、機材一式", rows_p="エフェクター・アンプ・キャビネット・チューナーはそれぞれ専用ページ。画面右上の STOMP・AMP・CAB・TUNER で切り替えます。",
 stomp_t="エフェクター", stomp_p="アンプの前に最大16台のペダルボードを組めます。画面には4台ずつ表示され、ドラッグで並べ替え。同じペダルを2台使うこともできます。ペダルを選ぶメニューはカテゴリー（歪み、モジュレーション、ディレイなど）だけが並び、選ぶと右にそのペダルが開きます。",
 room_t="部屋", room_p="2.2 の新機能：キャビを部屋に置けます。ボーカルブース、ベッドルーム、ライブルーム、ガレージ、ホールから選び、キャビとステレオの部屋マイクを床の上でドラッグ。部屋の隅に置くと、実際の部屋と同じように低音がふくらみます。部屋はサンプリングではなく計算で作っているので、動かすとなめらかに変わります。ROOM を入れるまではオフです。",
 cab_t="キャビネットとマイク", tun_t="チューナー", tun_p="専用ページのクロマチックチューナー。精度は約1セントで、ドロップチューニングにも対応。A4 = 420〜460 Hz、チューニング中のミュート付き。",
 ped_h=f"{NPED}台のエフェクター", ped_p="どれも定番ペダルがモデル。名前は SKUNK 独自のもので、元になったペダルを下に書いています。", ped_style="系",
 more_h="ほかにも",
 extra=[("オートゲイン","AUTO ON を押して数秒弾くだけで、ギターとインターフェースに合わせて入力レベルを自動調整。歪みすぎ・クリーンすぎを防ぎます。"),("デュアルモノ","ステレオトラックの左右を、別々のペダル・アンプ・キャビに通します。ダブリングした2本のギターが広がったまま。"),("日本語表示","プラグインの画面は日本語と英語に対応。ウィンドウは60〜200%に拡大縮小できます。")],
 aax_t="Pro Tools（AAX）", aax_i="Mac 用または Windows 用の AAX の zip をダウンロードし、<b>SKUNK.aaxplugin</b> を Avid の <b>Plug-Ins</b> フォルダにコピーします。",
 cta_h="つないで、すぐ弾ける。無料です。", cta_p="アカウント登録、ライセンスキー、有料版はありません。",
 sup_h="SKUNK を応援する", sup=[("☕ コーヒーで応援","https://buymeacoffee.com/studiodoreddo"),("ディスカッション","https://github.com/mackie1985/SKUNK/discussions"),("不具合を報告","https://github.com/mackie1985/SKUNK/issues/new/choose")],
),
}
OS_ICON={"mac":'<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M16.4 12.6c0-2.4 2-3.5 2-3.6-1.1-1.6-2.8-1.8-3.4-1.8-1.4-.1-2.8.9-3.5.9s-1.8-.8-3-.8C7 7.3 5.6 8.2 4.8 9.6c-1.7 2.9-.4 7.2 1.2 9.6.8 1.2 1.7 2.5 3 2.4 1.2 0 1.6-.8 3.1-.8s1.8.8 3.1.8c1.3 0 2.1-1.2 2.9-2.3.9-1.3 1.3-2.6 1.3-2.7 0 0-2.5-1-2.5-3.9zM14.1 5.5c.6-.8 1.1-1.9 1-3-1 0-2.1.7-2.8 1.4-.6.7-1.1 1.8-1 2.9 1.1.1 2.2-.5 2.8-1.3z"/></svg>',
 "win":'<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M3 5.5 10.4 4.5v7H3zM11.4 4.3 21 3v8.5h-9.6zM3 12.5h7.4v7L3 18.5zM11.4 12.5H21V21l-9.6-1.3z"/></svg>',
 "linux":'<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 2c-2.3 0-3.6 1.9-3.6 4.6 0 1.4-.4 2.4-1.4 3.8-1.2 1.6-2.4 3.7-2.4 6 0 .6.1 1.1.3 1.6-.6.4-1.4.6-1.4 1.3 0 .9 1.6 1 3.2 1.6 1 .4 1.8.9 2.6.9.6 0 1.1-.3 1.4-.8h2.6c.3.5.8.8 1.4.8.8 0 1.6-.5 2.6-.9 1.6-.6 3.2-.7 3.2-1.6 0-.7-.8-.9-1.4-1.3.2-.5.3-1 .3-1.6 0-2.3-1.2-4.4-2.4-6-1-1.4-1.4-2.4-1.4-3.8C15.6 3.9 14.3 2 12 2zm-1.5 3.8c.4 0 .7.5.7 1.1s-.3 1.1-.7 1.1-.7-.5-.7-1.1.3-1.1.7-1.1zm3 0c.4 0 .7.5.7 1.1s-.3 1.1-.7 1.1-.7-.5-.7-1.1.3-1.1.7-1.1zM12 8.6c.8 0 1.9.6 1.9 1s-1.1 1-1.9 1-1.9-.6-1.9-1 1.1-1 1.9-1z"/></svg>'}
def page(L):
    t=T[L]; x=X[L]; r="" if L=="en" else "../"
    ld=[{"@context":"https://schema.org","@type":"SoftwareApplication","name":"SKUNK","alternateName":"SKUNK Amp Simulator",
         "applicationCategory":"MultimediaApplication","applicationSubCategory":"Guitar amp simulator (audio plug-in)",
         "operatingSystem":"macOS 11+, Windows 10/11, Linux","description":t["desc"],"url":BASE+t["path"],"downloadUrl":REPO+"/releases/latest",
         "image":BASE+"img/og.jpg","screenshot":[BASE+f"img/{a[0]}.jpg" for a in AMPS],"license":"https://www.gnu.org/licenses/agpl-3.0.html",
         "isAccessibleForFree":True,"offers":{"@type":"Offer","price":"0","priceCurrency":"USD"},
         "author":{"@type":"Person","name":"mackie1985","url":"https://github.com/mackie1985"},"sameAs":[REPO,"https://x.com/StudioDoreddo","https://buymeacoffee.com/studiodoreddo"]},
        {"@context":"https://schema.org","@type":"FAQPage","mainEntity":[{"@type":"Question","name":q,"acceptedAnswer":{"@type":"Answer","text":a}} for q,a in t["faq"]]}]
    e=html.escape
    F={h:p for h,p in t["feats"]}; fk=[h for h,_ in t["feats"]]  # 0 circuits,1 cab,2 tuner,3 gate,4 NAM,5 stomp,6 presets,7 plug-in
    def dl(cls=""):
        return f'''<div class="dl{cls}">
<a class="btn" data-os="mac" href="{DL}SKUNK-macOS.pkg">{OS_ICON["mac"]}{e(t["dlmac"])}</a>
<a class="btn" data-os="win" href="{DL}SKUNK-Windows-Setup.exe">{OS_ICON["win"]}{e(t["dlwin"])}</a>
<a class="btn" data-os="linux" href="{DL}SKUNK-Linux.tar.gz">{OS_ICON["linux"]}{e(t["dllin"])}</a>
</div>'''
    aax=f'{e(x["aax"])} <a href="{DL}SKUNK-AAX-macOS.zip">{e(x["aax_mac"])}</a> · <a href="{DL}SKUNK-AAX-Windows.zip">{e(x["aax_win"])}</a>'
    amps="".join(f'''<article class="amp" data-k="{"bass" if i in BASS else "gtr"}"><a class="zoom" href="{r}img/{i}.jpg" aria-label="{e(x["zoom"])}: {e(n)}"><img src="{r}img/{i}.jpg" alt="SKUNK {e(n)} amp panel" loading="lazy" width="1400" height="687"></a><div class="ab"><h3>{e(n)}<span class="tag">{e(x["t_bass"] if i in BASS else x["t_gtr"])}</span></h3><p>{e(en if L=="en" else ja)}</p></div></article>''' for i,n,en,ja in AMPS)
    amps+=f'<article class="amp nam" data-k="gtr bass"><div class="ab"><h3>{e(x["nam_t"])}</h3><p>{e(x["nam_p"])}</p></div></article>'
    k=[a[0] for a in AMPS].index("silver2555")
    sl=[("hero","Silver 25/55")]+[(i,n) for i,n,_,_ in AMPS[k+1:]+AMPS[:k]]
    slides="".join((f'<img class="on" src="{r}img/{i}.jpg"' if j==0 else f'<img data-src="{r}img/{i}.jpg"')+f' data-name="{e(n)}" alt="SKUNK {e(n)} amp panel" width="1400" height="687">' for j,(i,n) in enumerate(sl))
    nb=sum(1 for a in AMPS if a[0] in BASS)
    filt=f'''<div class="filt" role="group" hidden><button type="button" data-f="all" aria-pressed="true">{e(x["f_all"])} <span>{len(AMPS)}</span></button><button type="button" data-f="gtr" aria-pressed="false">{e(x["f_gtr"])} <span>{len(AMPS)-nb}</span></button><button type="button" data-f="bass" aria-pressed="false">{e(x["f_bass"])} <span>{nb}</span></button></div>'''
    rows=[(x["stomp_t"],x["stomp_p"],"stomppage","pedals"),(x["cab_t"],F[fk[1]],"cabpage",None),(x["room_t"],x["room_p"],"roompage",None),(x["tun_t"],x["tun_p"],"tuner",None)]
    rowh="".join(f'''<div class="row"><a class="zoom shot" href="{r}img/{img}.jpg" aria-label="{e(x["zoom"])}: {e(h)}"><img src="{r}img/{img}.jpg" alt="SKUNK {e(h)}" loading="lazy" width="1400" height="687"></a><div><h3>{e(h)}</h3><p>{e(p)}</p>{f'<p><a href="#{link}">{e(x["ped_h"])} ↓</a></p>' if link else ""}</div></div>''' for h,p,img,link in rows)
    peds="".join(f'''<div class="pc"><h3>{e(ce if L=="en" else cj)} <span>{len(ps)}</span></h3><ul>{"".join(f"<li><b>{e(n)}</b><small>{e(a)}{'' if a=='harmonizer' else (' '+x['ped_style'] if L=='en' else x['ped_style'])}</small></li>" for n,a in ps)}</ul></div>''' for ce,cj,ps in PEDALS)
    if L=="ja": peds=peds.replace("<small>harmonizer</small>","<small>ハーモナイザー</small>")
    more=[(fk[0],F[fk[0]]),(fk[4],F[fk[4]]),(fk[3],F[fk[3]])]+x["extra"]+[(fk[6],F[fk[6]]),(fk[7],F[fk[7]])]
    feats="".join(f"<div class='f'><h3>{e(h)}</h3><p>{e(p)}</p></div>" for h,p in more)
    inst="".join(f"<li class='f'><h3>{e(h)}</h3><p>{p}</p></li>" for h,p in t["inst"]+[(x["aax_t"],x["aax_i"])])
    faq="".join(f"<details><summary>{e(q)}</summary><p>{e(a)}</p></details>" for q,a in t["faq"])
    stats="".join(f"<li><b>{e(a)}</b><span>{e(b)}</span></li>" for a,b in x["stats"])
    badges="".join(f"<li>{e(b)}</li>" for b in x["badges"])
    sup="".join(f'<a class="btn ghost" href="{u}">{e(n)}</a>' for n,u in x["sup"])
    return f'''<!DOCTYPE html>
<html lang="{t["lang"]}">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{e(t["title"])}</title>
<meta name="description" content="{e(t["desc"])}">
<meta name="google-site-verification" content="zUQcaIjj2xVfzD5mFMa1HAmQD-ziFhI6TOk2Vp5JVZs">
<meta name="theme-color" content="#141317">
<link rel="canonical" href="{BASE}{t["path"]}">
<link rel="alternate" hreflang="en" href="{BASE}">
<link rel="alternate" hreflang="ja" href="{BASE}ja/">
<link rel="alternate" hreflang="x-default" href="{BASE}">
<link rel="icon" href="{r}img/favicon.png">
<link rel="apple-touch-icon" href="{r}img/icon-180.png">
<meta property="og:type" content="website">
<meta property="og:site_name" content="SKUNK">
<meta property="og:title" content="{e(t["title"])}">
<meta property="og:description" content="{e(t["desc"])}">
<meta property="og:url" content="{BASE}{t["path"]}">
<meta property="og:image" content="{BASE}img/og.jpg">
<meta property="og:locale" content="{"en_US" if L=="en" else "ja_JP"}">
<meta name="twitter:card" content="summary_large_image">
<meta name="twitter:site" content="@StudioDoreddo">
<script type="application/ld+json">{json.dumps(ld,ensure_ascii=False)}</script>
<style>
:root{{color-scheme:dark;--bg:#141317;--bg2:#19181d;--panel:#1f1e24;--line:#2e2c34;--ink:#efede7;--mute:#a8a6ae;--acc:#e9d9a8;--acc2:#c9a85a;--red:#d8453b}}
*{{box-sizing:border-box;min-width:0}}html{{scroll-behavior:smooth;scroll-padding-top:76px}}
body{{margin:0;background:var(--bg);color:var(--ink);font:16px/1.7 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,"Hiragino Sans","Hiragino Kaku Gothic ProN","Noto Sans JP",Meiryo,sans-serif;overflow-x:clip}}
a{{color:var(--acc)}}img{{max-width:100%;height:auto;display:block}}
.vh{{position:absolute;width:1px;height:1px;overflow:hidden;clip:rect(0 0 0 0);white-space:nowrap}}
:focus-visible{{outline:2px solid var(--acc);outline-offset:3px}}
.wrap{{max-width:1180px;margin:0 auto;padding:0 24px}}
header.top{{position:sticky;top:0;z-index:20;background:rgba(20,19,23,.86);backdrop-filter:blur(12px);-webkit-backdrop-filter:blur(12px);border-bottom:1px solid transparent;transition:border-color .2s}}
header.top.sc{{border-bottom-color:var(--line)}}
header.top .wrap{{display:flex;align-items:center;gap:20px;height:64px}}
header.top .logo img{{height:34px;width:auto}}
header.top nav{{display:flex;gap:22px;margin-left:auto;align-items:center}}
header.top nav a{{color:var(--mute);text-decoration:none;font-size:15px;white-space:nowrap}}header.top nav a:hover{{color:var(--ink)}}
header.top .get{{padding:7px 16px;border-radius:999px;background:var(--acc);color:#1a1814;font-weight:700}}header.top .get:hover{{color:#1a1814;filter:brightness(1.08)}}
.hero{{padding:56px 0 64px;text-align:center;background:radial-gradient(ellipse 80% 60% at 50% 0,rgba(233,217,168,.10),transparent 70%)}}
.badges{{list-style:none;display:flex;flex-wrap:wrap;justify-content:center;gap:8px;padding:0;margin:0 0 22px}}
.badges li{{font-size:13px;padding:4px 12px;border:1px solid var(--line);border-radius:999px;color:var(--mute);background:var(--bg2)}}
.badges li:first-child{{color:var(--acc);border-color:rgba(233,217,168,.4)}}
.hero h1{{font-size:clamp(22px,5.6vw,60px);line-height:1.08;text-wrap:balance;margin:0 0 18px;letter-spacing:-.025em}}
.hero h1 span{{display:block;font-size:.5em;color:var(--mute);font-weight:600;letter-spacing:0;margin-bottom:8px}}
.hero p.sub{{font-size:clamp(17px,2vw,20px);color:var(--mute);max-width:740px;margin:0 auto 30px}}
.dl{{display:flex;gap:12px;justify-content:center;flex-wrap:wrap}}
.btn{{display:inline-flex;align-items:center;gap:10px;min-height:48px;padding:12px 22px;border-radius:12px;border:1px solid var(--line);background:var(--panel);color:var(--ink);text-decoration:none;font-weight:650}}
.btn svg{{width:20px;height:20px;fill:currentColor;flex:none}}
.btn.primary{{background:var(--acc);color:#1a1814;border-color:var(--acc)}}.btn:hover{{filter:brightness(1.1)}}
.btn.ghost{{background:transparent}}
.note{{color:var(--mute);font-size:14px;margin:16px 0 0}}.note a{{color:var(--mute)}}
.hero-shot{{margin:44px auto 0;border-radius:16px;overflow:hidden;border:1px solid var(--line);box-shadow:0 30px 90px rgba(0,0,0,.55),0 0 0 6px rgba(255,255,255,.02)}}
.slides{{position:relative}}
.slides img{{position:absolute;top:0;left:0;width:100%;height:100%;opacity:0;transition:opacity 1.2s ease}}
.slides img:first-child{{position:relative}}.slides img.on{{opacity:1}}
.slides .cap{{position:absolute;left:14px;bottom:12px;padding:4px 12px;border-radius:8px;background:rgba(20,19,23,.78);color:var(--ink);font-size:14px;font-weight:600}}
.slides .pp{{position:absolute;right:12px;bottom:10px;width:34px;height:34px;border-radius:50%;border:1px solid var(--line);background:rgba(20,19,23,.78);color:var(--ink);font-size:12px;cursor:pointer}}
.stats{{list-style:none;display:grid;grid-template-columns:repeat(5,minmax(0,1fr));margin:0;padding:0;border-top:1px solid var(--line);border-bottom:1px solid var(--line);background:var(--bg2)}}
.stats li{{padding:22px 10px;text-align:center;border-left:1px solid var(--line)}}.stats li:first-child{{border-left:0}}
.stats b{{display:block;font-size:clamp(26px,3.4vw,38px);line-height:1.1;color:var(--acc)}}.stats span{{color:var(--mute);font-size:14px}}
section{{padding:80px 0}}section+section{{border-top:1px solid var(--line)}}
section h2{{font-size:clamp(28px,3.6vw,40px);line-height:1.15;margin:0 0 12px;letter-spacing:-.015em}}
p.lead{{color:var(--mute);max-width:720px;margin:0 0 28px;font-size:17px}}
.filt{{display:flex;gap:8px;flex-wrap:wrap;margin:0 0 24px}}
.filt button{{font:inherit;font-size:15px;min-height:44px;padding:8px 18px;border-radius:999px;border:1px solid var(--line);background:var(--panel);color:var(--mute);cursor:pointer}}
.filt button span{{opacity:.7;margin-left:4px}}.filt button[aria-pressed=true]{{background:var(--ink);color:var(--bg);border-color:var(--ink)}}
.amps{{display:grid;grid-template-columns:repeat(auto-fill,minmax(270px,1fr));gap:20px}}
.amp{{background:var(--panel);border:1px solid var(--line);border-radius:14px;overflow:hidden;display:flex;flex-direction:column;transition:border-color .2s,transform .2s}}
.amp:hover{{border-color:#454250;transform:translateY(-2px)}}
.amp .zoom{{display:block;overflow:hidden}}.amp .zoom img{{transition:transform .4s}}.amp:hover .zoom img{{transform:scale(1.03)}}
.ab{{padding:14px 18px 18px}}.amp h3{{margin:0 0 6px;font-size:19px;display:flex;align-items:center;gap:10px;justify-content:space-between}}
.tag{{font-size:12px;font-weight:600;color:var(--mute);border:1px solid var(--line);border-radius:999px;padding:1px 9px;white-space:nowrap}}
.amp[data-k=bass] .tag{{color:var(--acc2);border-color:rgba(201,168,90,.45)}}
.amp p{{margin:0;color:var(--mute);font-size:15px;line-height:1.6}}
.amp.nam{{border-style:dashed;background:transparent;justify-content:center;min-height:180px}}.amp.nam h3{{color:var(--acc)}}
.amp[hidden]{{display:none}}
.row{{display:grid;grid-template-columns:minmax(0,1.45fr) minmax(0,1fr);gap:44px;align-items:center;margin-top:56px}}
.row:nth-child(even){{grid-template-columns:minmax(0,1fr) minmax(0,1.45fr)}}.row:nth-child(even) .shot{{order:2}}
.row h3{{font-size:24px;margin:0 0 10px}}.row p{{color:var(--mute);margin:0 0 10px}}
.shot{{display:block;border-radius:14px;overflow:hidden;border:1px solid var(--line);box-shadow:0 20px 60px rgba(0,0,0,.45)}}
.peds{{columns:250px 4;column-gap:18px}}
.pc{{background:var(--panel);border:1px solid var(--line);border-radius:14px;padding:18px 20px;break-inside:avoid;margin-bottom:18px}}
.pc h3{{margin:0 0 10px;font-size:16px;color:var(--acc)}}.pc h3 span{{color:var(--mute);font-weight:500;margin-left:4px}}
.pc ul{{list-style:none;margin:0;padding:0}}.pc li{{display:flex;justify-content:space-between;gap:10px;padding:6px 0;border-top:1px solid var(--line);font-size:15px}}.pc li:first-child{{border-top:0}}
.pc small{{color:var(--mute);font-size:13px;text-align:right;white-space:nowrap}}
.grid{{display:grid;grid-template-columns:repeat(auto-fill,minmax(250px,1fr));gap:18px;padding:0;margin:0;list-style:none}}
.f{{background:var(--panel);border:1px solid var(--line);border-radius:14px;padding:20px 22px}}.f h3{{margin:0 0 6px;font-size:17px;color:var(--acc)}}.f p{{margin:0;color:var(--mute);font-size:15px}}
ol.grid{{counter-reset:s}}ol.grid .f h3::before{{counter-increment:s;content:counter(s);display:inline-grid;place-items:center;width:26px;height:26px;margin-right:10px;border-radius:50%;background:var(--acc);color:#1a1814;font-size:14px}}
code{{background:#2a2830;padding:1px 6px;border-radius:5px}}
.cta{{text-align:center;background:linear-gradient(180deg,var(--bg2),var(--bg));}}
.cta h2{{margin-bottom:8px}}.cta p.lead{{margin:0 auto 28px}}
.sup{{margin-top:40px;color:var(--mute)}}.sup h3{{font-size:15px;margin:0 0 12px;font-weight:600}}.sup .dl .btn{{min-height:44px;padding:9px 18px;font-weight:600}}
.faq{{max-width:860px}}
details{{background:var(--panel);border:1px solid var(--line);border-radius:12px;padding:16px 20px;margin-bottom:10px}}summary{{cursor:pointer;font-weight:650}}details p{{color:var(--mute);margin:10px 0 0}}
footer{{border-top:1px solid var(--line);padding:36px 0 52px;color:var(--mute);font-size:14px}}footer a{{color:var(--mute);margin-right:16px}}
dialog{{border:0;padding:0;background:transparent;max-width:min(1400px,96vw);color:var(--ink)}}dialog::backdrop{{background:rgba(8,8,10,.88)}}
dialog img{{border-radius:12px;max-height:84vh;width:auto;margin:0 auto}}dialog p{{text-align:center;margin:10px 0 0}}
dialog button{{position:absolute;top:8px;right:8px;width:44px;height:44px;border-radius:50%;border:1px solid var(--line);background:rgba(20,19,23,.85);color:var(--ink);font-size:20px;cursor:pointer}}
@media (max-width:860px){{.row,.row:nth-child(even){{grid-template-columns:minmax(0,1fr);gap:20px;margin-top:40px}}.row:nth-child(even) .shot{{order:0}}}}
@media (max-width:760px){{header.top nav a.sec{{display:none}}section{{padding:60px 0}}.stats{{grid-template-columns:repeat(3,minmax(0,1fr))}}.stats li:nth-child(4){{border-left:0}}.stats li:nth-child(n+4){{border-top:1px solid var(--line)}}}}
@media (max-width:520px){{.wrap{{padding:0 16px}}.dl .btn{{width:100%;justify-content:center}}.badges li:nth-child(n+4){{display:none}}.hero{{padding-top:36px}}}}
@media (prefers-reduced-motion:reduce){{html{{scroll-behavior:auto}}.slides img,.amp,.amp .zoom img{{transition:none}}.amp:hover,.amp:hover .zoom img{{transform:none}}}}
</style>
</head>
<body>
<header class="top"><div class="wrap"><a class="logo" href="{r or "./"}"><img src="{r}logo-dark.png" alt="SKUNK" width="116" height="34"></a>
<nav><a class="sec" href="#amps">{e(t["amps_h"])}</a><a class="sec" href="#features">{e(x["nav_feat"])}</a><a class="sec" href="#install">{e(t["inst_h"])}</a><a class="sec" href="#faq">{e(x["nav_faq"])}</a><a href="{t["otherhref"]}" hreflang="{"ja" if L=="en" else "en"}">{t["other"]}</a><a class="get" href="#dl">{e(x["get"])}</a></nav></div></header>
<main>
<div class="hero"><div class="wrap">
<ul class="badges">{badges}</ul>
<h1><span>SKUNK<i class="vh"> — </i></span>{e(t["h1"])}</h1>
<p class="sub">{e(t["sub"])}</p>
<div id="dl">{dl()}</div>
<p class="note">{e(t["dlnote"])}<br>{aax} · <a href="{REPO}/releases">{e(t["allrel"])}</a></p>
<div class="hero-shot slides" role="region" aria-roledescription="carousel" aria-label="{e(t["sl_label"])}">{slides}<span class="cap">Silver 25/55</span><button type="button" class="pp" hidden data-pause="{e(t["sl_pause"])}" data-play="{e(t["sl_play"])}"></button></div>
</div></div>
<ul class="stats">{stats}</ul>
<section id="amps"><div class="wrap"><h2>{e(t["amps_h"])}</h2><p class="lead">{e(t["amps_p"])}</p>{filt}<div class="amps">{amps}</div></div></section>
<section id="features"><div class="wrap"><h2>{e(x["rows_h"])}</h2><p class="lead">{e(x["rows_p"])}</p>{rowh}</div></section>
<section id="pedals"><div class="wrap"><h2>{e(x["ped_h"])}</h2><p class="lead">{e(x["ped_p"])}</p><div class="peds">{peds}</div></div></section>
<section><div class="wrap"><h2>{e(x["more_h"])}</h2><div class="grid">{feats}</div></div></section>
<section id="install"><div class="wrap"><h2>{e(t["inst_h"])}</h2><ol class="grid">{inst}</ol></div></section>
<section id="faq"><div class="wrap"><h2>{e(t["faq_h"])}</h2><div class="faq">{faq}</div></div></section>
<section class="cta"><div class="wrap"><h2>{e(x["cta_h"])}</h2><p class="lead">{e(x["cta_p"])}</p>{dl(" dl2")}<p class="note">{e(t["dlnote"])}<br>{aax}</p>
<div class="sup"><h3>{e(x["sup_h"])}</h3><div class="dl">{sup}</div></div></div></section>
</main>
<footer><div class="wrap">
<p><a href="{REPO}">GitHub</a><a href="https://x.com/StudioDoreddo">X @StudioDoreddo</a><a href="https://buymeacoffee.com/studiodoreddo">{"☕ Buy Me a Coffee" if L=="en" else "☕ コーヒーで応援"}</a><a href="{REPO}/blob/main/CODE_SIGNING_POLICY.md">{e(t["sign"])}</a><a href="{REPO}/blob/main/LICENSE.md">{e(t["lic"])}</a></p>
<p>{e(t["foot_tm"])}</p><p>© 2026 mackie1985 · Studio Doreddo</p>
</div></footer>
<dialog id="lb"><button type="button" aria-label="{e(x["close"])}">✕</button><img alt=""><p></p></dialog>
<script>
(function(){{var p=(navigator.userAgentData&&navigator.userAgentData.platform)||navigator.platform||navigator.userAgent;var os=/Mac/i.test(p)?"mac":/Win/i.test(p)?"win":/Linux/i.test(p)?"linux":"";
if(!os)return;document.querySelectorAll('.dl [data-os="'+os+'"]').forEach(function(b){{b.classList.add("primary");b.parentNode.insertBefore(b,b.parentNode.firstChild);}});}})();
</script>
<script>
(function(){{var s=document.querySelector(".slides");if(!s)return;var im=s.querySelectorAll("img"),cap=s.querySelector(".cap"),b=s.querySelector(".pp"),i=0,t=null;
function ld(k){{var x=im[k];if(x.dataset.src){{x.src=x.dataset.src;x.removeAttribute("data-src");}}}}
function next(){{if(document.hidden)return;var n=(i+1)%im.length,x=im[n];ld(n);if(!(x.complete&&x.naturalWidth))return;im[i].classList.remove("on");x.classList.add("on");cap.textContent=x.dataset.name;i=n;ld((n+1)%im.length);}}
function set(on){{clearInterval(t);t=on?setInterval(next,4000):null;b.textContent=on?"\\u275A\\u275A":"\\u25B6";b.setAttribute("aria-label",on?b.dataset.pause:b.dataset.play);b.title=b.getAttribute("aria-label");}}
b.hidden=false;b.addEventListener("click",function(){{set(!t);}});ld(1);
set(!(window.matchMedia&&matchMedia("(prefers-reduced-motion: reduce)").matches));}})();
</script>
<script>
(function(){{var h=document.querySelector("header.top");function sc(){{h.classList.toggle("sc",window.scrollY>8);}}addEventListener("scroll",sc,{{passive:true}});sc();
var f=document.querySelector(".filt");if(f){{f.hidden=false;f.addEventListener("click",function(ev){{var b=ev.target.closest("button");if(!b)return;var k=b.dataset.f;
f.querySelectorAll("button").forEach(function(x){{x.setAttribute("aria-pressed",x===b?"true":"false");}});
document.querySelectorAll(".amp").forEach(function(a){{a.hidden=!(k==="all"||a.dataset.k.split(" ").indexOf(k)>=0);}});}});}}
var d=document.getElementById("lb");if(!d||!d.showModal)return;var di=d.querySelector("img"),dp=d.querySelector("p");
document.addEventListener("click",function(ev){{var a=ev.target.closest("a.zoom");if(!a)return;ev.preventDefault();var g=a.querySelector("img");di.src=a.href;di.alt=g.alt;
var c=a.closest(".amp,.row");dp.textContent=c?c.querySelector("h3").firstChild.textContent:"";d.showModal();}});
d.addEventListener("click",function(ev){{if(ev.target===d||ev.target.closest("button"))d.close();}});}})();
</script>
</body>
</html>
'''
import os
D=os.path.join(os.path.dirname(os.path.abspath(__file__)),"..","docs")+"/"  # repo docs/ folder
open(D+"index.html","w").write(page("en"))
open(D+"ja/index.html","w").write(page("ja"))
open(D+"robots.txt","w").write(f"User-agent: *\nAllow: /\nSitemap: {BASE}sitemap.xml\n")
open(D+"sitemap.xml","w").write(f'''<?xml version="1.0" encoding="UTF-8"?>
<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9" xmlns:xhtml="http://www.w3.org/1999/xhtml">
<url><loc>{BASE}</loc><xhtml:link rel="alternate" hreflang="ja" href="{BASE}ja/"/><xhtml:link rel="alternate" hreflang="en" href="{BASE}"/></url>
<url><loc>{BASE}ja/</loc><xhtml:link rel="alternate" hreflang="en" href="{BASE}"/><xhtml:link rel="alternate" hreflang="ja" href="{BASE}ja/"/></url>
</urlset>
''')
open(D+".nojekyll","w").write("")
print("ok")
 
