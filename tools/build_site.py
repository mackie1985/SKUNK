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
 ("bass300","Bass 300","The classic rock bass sound: a 300W tube bass head with 5-way midrange and ultra lo / ultra hi, after the SVT. Comes with an 8x10 cabinet.","SVT を元にした、ロックベースの定番サウンド。300W の真空管ベースヘッドで、5段階のミッド周波数とウルトラ・ロー／ハイ付き。8x10 キャビネットも搭載。"),
 ("bass800","Bass 800","Punchy, bright solid-state bass with the famous growl, voicing filters and a 4-band EQ, after the 800RB. Comes with a 4x10 + horn cabinet.","800RB を元にした、パンチがあって明るいソリッドステートのベースアンプ。BOOST で出るおなじみの唸り、ボイシングフィルター、4バンドEQ。4x10＋ホーンのキャビネットも搭載。"),
 ("rackdi","Rack DI","A rackmount bass preamp / DI with tube amp emulation, blend and active 3-band EQ, after the SansAmp RBI. Straight to the desk, no cabinet needed.","SansAmp RBI を元にした、ラック型のベース用プリアンプ／DI。真空管アンプのエミュレーション、ブレンド、アクティブ3バンドEQ付きで、キャビなしで直接ミキサーへ。"),
]
T={
"en":dict(lang="en",path="",title="SKUNK – Free Guitar Amp Simulator (VST3 / AU / Standalone) · Open Source",
 desc="SKUNK is a free, open-source guitar amp simulator plug-in and standalone app for macOS, Windows and Linux: thirteen guitar amps, four bass amps and a bass preamp / DI (tube and solid-state), stomp boxes, cabinets, IR loader, noise gate and tuner.",
 h1="Free guitar amp simulator", sub="Eighteen classic amp sounds (including bass), stomp boxes, cabinets, an IR loader and a tuner. VST3, AU and standalone for macOS, Windows and Linux. Free and open source.",
 dlmac="Download for macOS", dlwin="Download for Windows", dllin="Download for Linux", dlnote="macOS 11+ (Apple Silicon & Intel) · Windows 10/11 64-bit · Linux x86-64 · No account, no license key",
 allrel="All releases & source code", amps_h="Eighteen amps", amps_p="From sparkling cleans to modern high gain. Each model follows the circuit of the amp it is named after, with the controls you expect.",
 feat_h="Everything you need to plug in and play",
 feats=[("Real amp circuits","Tone stacks from real component values, tube gain stages, power tubes driving a moving speaker, physically modelled spring reverb and 4× oversampling."),("Cabinets & mic placement","Built-in 1x12 (blackface, tweed, Californian combo), 2x12 (open and closed) and 4x12 (Vintage, Old Green, Standard, Birch) guitar cabinets and 8x10, 4x12, 4x10 + horn, 1x15 and 1x18 bass cabinets with two movable mics (dynamic, ribbon, condenser) whose sound is calculated from a model of the speaker cone, or load your own impulse responses (WAV)."),("Tuner","Accurate chromatic tuner on its own page, with mute."),("Noise gate & limiter","Gate with activity LED, output limiter, clip indicators on input and output."),("NAM captures","Load any Neural Amp Modeler (.nam) capture of a real amp, pedal or rig, with input, EQ and output controls."),("Stomp boxes","Up to 16 pedals in front of the amp (four at a time on screen; drag to reorder). Dynamics: Dyna Comp-style and 1176-style compressors, NS-2-style noise suppressor. Drive: Rangemaster-style treble booster, EP-style boost, DOD 250-style, TS-style, SD-1-style, BD-2-style and Klon-style overdrives, DS-1-style, RAT-style and HM-2-style distortion, Big Muff-style and Fuzz Face-style fuzz. Filter / EQ: Cry Baby-style wah, Mu-Tron-style envelope filter, GE-7-style graphic EQ. Modulation: CE-2-style chorus, BF-2-style and M117-style flangers, Phase 90-style phaser, Uni-Vibe-style vibe. Bass: SansAmp Bass Driver-style and B7K-style. Pitch: OC-2-style octaver and an intelligent harmonizer for twin-guitar solos. Delay: DM-2-style and Carbon Copy-style analog delays."),("Presets","Save your own sounds; SKUNK reopens the last preset you used."),("Plug-in & standalone","VST3 and AU plug-ins for your DAW, AAX for Pro Tools, plus a standalone app with ASIO support on Windows.")],
 inst_h="Install", inst=[("macOS","Open the .pkg. The first time, right-click it and choose <b>Open</b> (SKUNK is not notarized by Apple yet). Allow microphone access so the standalone app can hear your guitar."),("Windows","Run the installer. If SmartScreen warns about an unknown publisher, click <b>More info → Run anyway</b>."),("Linux","Unpack the .tar.gz and run <code>./install.sh</code>.")],
 faq_h="FAQ", faq=[("Is SKUNK really free?","Yes. SKUNK is free software under the GNU AGPLv3. There is no paid version, no account and no license key."),("Which DAWs does it work with?","Any host that loads VST3 plug-ins (Cubase, Reaper, Studio One, Ableton Live, Bitwig, FL Studio…) and, on macOS, Audio Unit hosts such as Logic Pro and GarageBand. For Pro Tools there is a signed AAX version (macOS / Windows): download SKUNK-AAX-macOS.zip or SKUNK-AAX-Windows.zip from the releases page and copy SKUNK.aaxplugin into the Avid Plug-Ins folder."),("Do I need an audio interface?","For playing live, yes: plug your guitar into the instrument (Hi-Z) input of an audio interface and select it in SKUNK's audio settings."),("Who made SKUNK?","mackie1985, a guitarist who didn't write a single line of code: every line was written by Claude (Anthropic), while he ordered features and tested every build by ear.")],
 foot_tm="Amp makers' names are trademarks of their respective owners and are used only to describe the sounds SKUNK is designed to resemble. SKUNK is not affiliated with or endorsed by any of them.",
 sign="Code signing policy", lic="Licence (AGPLv3)", other="日本語", otherhref="ja/", shots_h="Screenshots", tuner="Tuner"),
"ja":dict(lang="ja",path="ja/",title="SKUNK – 無料のギターアンプシミュレーター（VST3 / AU / スタンドアロン）｜オープンソース",
 desc="SKUNK は Mac・Windows・Linux で使える無料・オープンソースのギターアンプシミュレーター。ギターアンプ13台とベースアンプ4台・ベース用プリアンプ（真空管・ソリッドステート）、エフェクター、キャビネット、IR読み込み、ノイズゲート、チューナーを搭載。VST3 / AU / スタンドアロン。",
 h1="無料のギターアンプシミュレーター", sub="名機をモデルにしたアンプ18台（ベース用を含む）、エフェクター、キャビネット、IR読み込み、チューナー。VST3・AU・スタンドアロンで、Mac・Windows・Linux に対応。無料・オープンソース。",
 dlmac="Mac 版をダウンロード", dlwin="Windows 版をダウンロード", dllin="Linux 版をダウンロード", dlnote="macOS 11 以降（Apple Silicon / Intel）・Windows 10/11 64bit・Linux x86-64・アカウント登録やライセンスキーは不要",
 allrel="すべてのリリースとソースコード", amps_h="18台のアンプ", amps_p="きらびやかなクリーンから現代的なハイゲインまで。それぞれ元になったアンプの回路を再現し、おなじみのつまみで操作できます。",
 feat_h="つないですぐ弾けるための機能",
 feats=[("実機の回路を再現","実際の部品の値から作ったトーン回路、真空管らしい増幅段、動くスピーカーを駆動するパワー管、物理モデルのスプリングリバーブ、4倍オーバーサンプリング。"),("キャビネットとマイク","ギター用の 1x12（ブラックフェイス・ツイード・カリフォルニアンコンボ）・2x12（オープンバック・クローズドバック）・4x12（Vintage・Old Green・Standard・Birch）と、ベース用の 8x10・4x12・4x10＋ホーン・1x15・1x18 のキャビネットを内蔵。マイク2本（ダイナミック／リボン／コンデンサー）の位置と距離を動かせ、その音はスピーカーのコーンのモデルから計算します。手持ちの IR（WAV）も読み込めます。"),("チューナー","専用ページの高精度クロマチックチューナー。ミュート付き。"),("ノイズゲートとリミッター","動作がわかる LED 付きのゲート、出力リミッター、入出力のクリップ表示。"),("NAM キャプチャー","Neural Amp Modeler の .nam ファイル（実機のアンプやペダル、システムを AI で取り込んだモデル）を読み込めます。入力・EQ・出力つき。"),("エフェクター","アンプの前に最大16台（画面には4台ずつ、ドラッグで並べ替え）。ダイナミクス：ダイナコンプ系・1176系コンプ、NS-2系ノイズサプレッサー。歪み：レンジマスター系トレブルブースター、EP系ブースター、DOD 250系、TS系・SD-1系・BD-2系・クロン系オーバードライブ、DS-1系・RAT系・HM-2系ディストーション、ビッグマフ系・ファズフェイス系ファズ。フィルター／EQ：クライベイビー系ワウ、ミュートロン系エンベロープフィルター、GE-7系グラフィックEQ。モジュレーション：CE-2系コーラス、BF-2系・M117系フランジャー、フェイズ90系フェイザー、ユニバイブ系。ベース：サンズアンプ・ベースドライバー系、B7K系。ピッチ：OC-2系オクターバー、ツインギターのソロ用ハーモナイザー。ディレイ：DM-2系・カーボンコピー系アナログディレイ。"),("プリセット","自分の音を保存でき、次回は最後に使ったプリセットで起動します。"),("プラグインとアプリ","DAW 用の VST3・AU プラグイン、Pro Tools 用の AAX、単体で動くアプリ（Windows は ASIO 対応）。")],
 inst_h="インストール", inst=[("Mac","ダウンロードした .pkg を開きます。初回だけ、右クリック →「開く」を選んでください（Apple の公証をまだ受けていないため）。アプリ版はマイクの使用を許可すると、ギターの音が入ります。"),("Windows","インストーラーを実行します。「Windows によって PC が保護されました」と出たら「詳細情報」→「実行」を押してください。"),("Linux",".tar.gz を展開して <code>./install.sh</code> を実行します。")],
 faq_h="よくある質問", faq=[("本当に無料ですか？","はい。SKUNK は GNU AGPLv3 の自由なソフトウェアです。有料版、アカウント登録、ライセンスキーはありません。"),("どの DAW で使えますか？","VST3 プラグインが使える DAW（Cubase、Reaper、Studio One、Ableton Live、Bitwig、FL Studio など）と、Mac では Logic Pro や GarageBand などの AU 対応ソフトで使えます。Pro Tools 用には署名済みの AAX 版（Mac / Windows）があります。リリースページから SKUNK-AAX-macOS.zip または SKUNK-AAX-Windows.zip をダウンロードし、SKUNK.aaxplugin を Avid の Plug-Ins フォルダにコピーしてください。"),("オーディオインターフェースは必要ですか？","弾きながら使うなら必要です。ギターをインターフェースの楽器用入力（Hi-Z）につないで、SKUNK のオーディオ設定で選んでください。"),("誰が作ったのですか？","ギタリストの mackie1985 です。ただしコードは1行も書いていません。機能の注文と、全ビルドを弾いて確かめるテストだけを繰り返し、コードはすべて Claude（Anthropic）が書きました。")],
 foot_tm="アンプメーカー名は各社の商標で、SKUNK が目指した音を説明するためだけに使っています。SKUNK はそれらのメーカーと関係がなく、承認も受けていません。",
 sign="コード署名ポリシー", lic="ライセンス（AGPLv3）", other="English", otherhref="../", shots_h="スクリーンショット", tuner="チューナー"),
}
def page(L):
    t=T[L]; r="" if L=="en" else "../"
    ld=[{"@context":"https://schema.org","@type":"SoftwareApplication","name":"SKUNK","alternateName":"SKUNK Amp Simulator",
         "applicationCategory":"MultimediaApplication","applicationSubCategory":"Guitar amp simulator (audio plug-in)",
         "operatingSystem":"macOS 11+, Windows 10/11, Linux","description":t["desc"],"url":BASE+t["path"],"downloadUrl":REPO+"/releases/latest",
         "image":BASE+"img/og.jpg","screenshot":[BASE+f"img/{a[0]}.jpg" for a in AMPS],"license":"https://www.gnu.org/licenses/agpl-3.0.html",
         "isAccessibleForFree":True,"offers":{"@type":"Offer","price":"0","priceCurrency":"USD"},
         "author":{"@type":"Person","name":"mackie1985","url":"https://github.com/mackie1985"},"sameAs":[REPO,"https://x.com/StudioDoreddo","https://buymeacoffee.com/studiodoreddo"]},
        {"@context":"https://schema.org","@type":"FAQPage","mainEntity":[{"@type":"Question","name":q,"acceptedAnswer":{"@type":"Answer","text":a}} for q,a in t["faq"]]}]
    e=html.escape
    amps="".join(f'''<article class="amp"><img src="{r}img/{i}.jpg" alt="SKUNK {e(n)} amp panel" loading="lazy" width="1400" height="687"><h3>{e(n)}</h3><p>{e(en if L=="en" else ja)}</p></article>''' for i,n,en,ja in AMPS)
    feats="".join(f"<div class='f'><h3>{e(h)}</h3><p>{e(p)}</p></div>" for h,p in t["feats"])
    inst="".join(f"<div class='f'><h3>{e(h)}</h3><p>{p}</p></div>" for h,p in t["inst"])
    faq="".join(f"<details><summary>{e(q)}</summary><p>{e(a)}</p></details>" for q,a in t["faq"])
    return f'''<!DOCTYPE html>
<html lang="{t["lang"]}">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{e(t["title"])}</title>
<meta name="description" content="{e(t["desc"])}">
<meta name="google-site-verification" content="zUQcaIjj2xVfzD5mFMa1HAmQD-ziFhI6TOk2Vp5JVZs">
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
:root{{--bg:#141317;--panel:#1d1c21;--line:#2c2a31;--ink:#efede7;--mute:#a8a6ae;--acc:#e9d9a8;--acc2:#c9a85a}}
*{{box-sizing:border-box}}html{{scroll-behavior:smooth}}
body{{margin:0;background:var(--bg);color:var(--ink);font:16px/1.65 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,"Hiragino Sans","Hiragino Kaku Gothic ProN","Noto Sans JP",Meiryo,sans-serif}}
a{{color:var(--acc)}}img{{max-width:100%;height:auto;display:block}}
.wrap{{max-width:1120px;margin:0 auto;padding:0 24px}}
header.top{{display:flex;justify-content:space-between;align-items:center;padding:18px 0}}
header.top img{{height:40px;width:auto}}header.top nav a{{margin-left:20px;color:var(--mute);text-decoration:none;font-size:15px}}header.top nav a:hover{{color:var(--ink)}}
.hero{{padding:56px 0 40px;text-align:center}}
.hero h1{{font-size:clamp(30px,5vw,52px);line-height:1.15;margin:0 0 16px;letter-spacing:-.02em}}
.hero p.sub{{font-size:19px;color:var(--mute);max-width:720px;margin:0 auto 32px}}
.dl{{display:flex;gap:12px;justify-content:center;flex-wrap:wrap}}
.btn{{display:inline-block;padding:13px 22px;border-radius:10px;border:1px solid var(--line);background:var(--panel);color:var(--ink);text-decoration:none;font-weight:600}}
.btn.primary{{background:var(--acc);color:#1a1814;border-color:var(--acc)}}.btn:hover{{filter:brightness(1.08)}}
.note{{color:var(--mute);font-size:14px;margin-top:14px}}
.hero-shot{{margin:40px auto 0;border-radius:14px;overflow:hidden;border:1px solid var(--line);box-shadow:0 30px 80px rgba(0,0,0,.5)}}
section{{padding:56px 0;border-top:1px solid var(--line)}}
section h2{{font-size:30px;margin:0 0 10px;letter-spacing:-.01em}}section>.wrap>p.lead{{color:var(--mute);max-width:720px;margin:0 0 28px}}
.amps{{display:grid;grid-template-columns:repeat(auto-fill,minmax(320px,1fr));gap:22px}}
.amp{{background:var(--panel);border:1px solid var(--line);border-radius:12px;overflow:hidden}}.amp h3{{margin:14px 16px 4px;font-size:19px}}.amp p{{margin:0 16px 18px;color:var(--mute);font-size:15px}}
.grid{{display:grid;grid-template-columns:repeat(auto-fill,minmax(300px,1fr));gap:18px}}
.f{{background:var(--panel);border:1px solid var(--line);border-radius:12px;padding:18px 20px}}.f h3{{margin:0 0 6px;font-size:17px;color:var(--acc)}}.f p{{margin:0;color:var(--mute);font-size:15px}}
code{{background:#2a2830;padding:1px 6px;border-radius:5px}}
details{{background:var(--panel);border:1px solid var(--line);border-radius:10px;padding:14px 18px;margin-bottom:10px}}summary{{cursor:pointer;font-weight:600}}details p{{color:var(--mute);margin:10px 0 0}}
footer{{border-top:1px solid var(--line);padding:32px 0 48px;color:var(--mute);font-size:14px}}footer a{{color:var(--mute);margin-right:16px}}
</style>
</head>
<body>
<div class="wrap">
<header class="top"><a href="{r or "./"}"><img src="{r}logo-dark.png" alt="SKUNK" width="200" height="40"></a>
<nav><a href="#amps">{e(t["amps_h"])}</a><a href="#install">{e(t["inst_h"])}</a><a href="{REPO}">GitHub</a><a href="{t["otherhref"]}" hreflang="{"ja" if L=="en" else "en"}">{t["other"]}</a></nav></header>
<div class="hero">
<h1>SKUNK — {e(t["h1"])}</h1>
<p class="sub">{e(t["sub"])}</p>
<div class="dl" id="dl">
<a class="btn" data-os="mac" href="{DL}SKUNK-macOS.pkg">{e(t["dlmac"])}</a>
<a class="btn" data-os="win" href="{DL}SKUNK-Windows-Setup.exe">{e(t["dlwin"])}</a>
<a class="btn" data-os="linux" href="{DL}SKUNK-Linux.tar.gz">{e(t["dllin"])}</a>
</div>
<p class="note">{e(t["dlnote"])}<br><a href="{REPO}/releases">{e(t["allrel"])}</a></p>
<div class="hero-shot"><img src="{r}img/hero.jpg" alt="SKUNK guitar amp simulator – Silver 25/55 amp" width="1400" height="687"></div>
</div>
</div>
<section id="amps"><div class="wrap"><h2>{e(t["amps_h"])}</h2><p class="lead">{e(t["amps_p"])}</p><div class="amps">{amps}</div></div></section>
<section><div class="wrap"><h2>{e(t["feat_h"])}</h2><div class="grid">{feats}</div>
<div class="hero-shot" style="max-width:860px"><img src="{r}img/stomppage.jpg" alt="SKUNK stomp boxes" loading="lazy" width="1400" height="687"></div>
<div class="hero-shot" style="max-width:860px"><img src="{r}img/cabpage.jpg" alt="SKUNK cabinet mic placement" loading="lazy" width="1400" height="687"></div>
<div class="hero-shot" style="max-width:860px"><img src="{r}img/tuner.jpg" alt="SKUNK {e(t["tuner"])}" loading="lazy" width="1400" height="687"></div></div></section>
<section id="install"><div class="wrap"><h2>{e(t["inst_h"])}</h2><div class="grid">{inst}</div></div></section>
<section id="faq"><div class="wrap"><h2>{e(t["faq_h"])}</h2>{faq}</div></section>
<footer><div class="wrap">
<p><a href="{REPO}">GitHub</a><a href="https://x.com/StudioDoreddo">X @StudioDoreddo</a><a href="https://buymeacoffee.com/studiodoreddo">{"☕ Buy Me a Coffee" if L=="en" else "☕ コーヒーで応援"}</a><a href="{REPO}/blob/main/CODE_SIGNING_POLICY.md">{e(t["sign"])}</a><a href="{REPO}/blob/main/LICENSE.md">{e(t["lic"])}</a></p>
<p>{e(t["foot_tm"])}</p><p>© 2026 mackie1985 · Studio Doreddo</p>
</div></footer>
<script>
(function(){{var p=(navigator.userAgentData&&navigator.userAgentData.platform)||navigator.platform||navigator.userAgent;var os=/Mac/i.test(p)?"mac":/Win/i.test(p)?"win":/Linux/i.test(p)?"linux":"";
if(!os)return;var b=document.querySelector('#dl [data-os="'+os+'"]');if(b){{b.classList.add("primary");b.parentNode.insertBefore(b,b.parentNode.firstChild);}}}})();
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
