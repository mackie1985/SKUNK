# Japanese UI text. Edit the table, then run:  python3 tools/gen_lang.py
# It writes Source/LangTable.inc with the text as octal escapes, so every compiler reads it
# the same way whatever its source encoding.
import os
# English UI text -> Japanese. Keys must match the English strings in the code exactly.
JA = [
("Save","保存"),("Delete","削除"),("Cancel","キャンセル"),("OK","OK"),
("Load IR...","IR読込..."),("LOAD MODEL...","モデル読込..."),
("+  ADD PEDAL","+  ペダルを追加"),("+ 4 SLOTS","+ 4スロット"),("- 4 SLOTS","- 4スロット"),
("Learn","学習"),("Clear","クリア"),("Download","ダウンロード"),("Later","あとで"),("Skip this version","このバージョンをスキップ"),
("Mute output","出力をミュート"),("My footswitch alternates 127 / 0 (toggle type)","フットスイッチが 127 / 0 を交互に送る（トグルタイプ）"),
("Remove pedal","ペダルを外す"),("Change or remove this pedal","ペダルの変更・削除"),
("Add four more slots (scroll right to see them)","スロットを4つ追加（右にスクロールして表示）"),
("Remove the last four slots (only when they are empty)","最後の4スロットを削除（空のときだけ）"),
("Load a Neural Amp Modeler capture (.nam)","Neural Amp Modeler のキャプチャ（.nam）を読み込む"),
("MIDI footswitch: presets, pedals on/off, tuner","MIDIフットスイッチ：プリセット、ペダルのオン／オフ、チューナー"),
("Settings","設定"),
("Drag the pedal up / down. Automate PEDAL in your DAW, or map a MIDI expression pedal to it.","ペダルを上下にドラッグ。DAWで PEDAL をオートメーションするか、MIDIのエクスプレッションペダルを割り当てられます。"),
("SPEED: drag the foot control up / down.","SPEED：フットコントロールを上下にドラッグ。"),
("DYNAMICS","ダイナミクス"),("DRIVE","ドライブ"),("FILTER / EQ","フィルター / EQ"),("MODULATION","モジュレーション"),
("PITCH","ピッチ"),("BASS","ベース"),("DELAY","ディレイ"),
("QUALITY","品質"),("High (4x oversampling)","高品質（4倍オーバーサンプリング）"),
("Eco (2x oversampling, less CPU)","エコ（2倍オーバーサンプリング、CPU負荷が軽い）"),
("Check for updates","アップデートを確認"),("About SKUNK...","SKUNKについて..."),
("LANGUAGE","言語 / LANGUAGE"),("Automatic (system language)","自動（システムの言語）"),
("The new language is used the next time the SKUNK window opens (in the standalone app: after a restart).",
 "新しい言語は、次にSKUNKのウィンドウを開いたときから使われます（スタンドアロン版は再起動後）。"),
("Language","言語"),
("GUITAR AMPS","ギターアンプ"),("BASS AMPS","ベースアンプ"),("CAPTURES","キャプチャー"),
("Learn again (play for a few seconds)","もう一度学習する（数秒弾いてください）"),
("Turn Auto Gain off","オートゲインをオフにする"),
("MEASURING","測定中"),
("Dual Mono: left and right each go through their own pedals, amp and cabinet with the same settings (e.g. two double-tracked takes). Uses about twice the CPU.",
 "デュアルモノ：左右をそれぞれ別のペダル・アンプ・キャビネットに同じ設定で通します（ダブルトラッキングした2テイクなど）。CPU負荷は約2倍です。"),
("Dual Mono needs a stereo input. Use SKUNK on a stereo track (in a DAW).",
 "デュアルモノにはステレオ入力が必要です。DAWのステレオトラックでSKUNKを使ってください。"),
("Dual Mono needs a stereo input. In Options > Audio/MIDI Settings, tick two inputs (e.g. 1 and 2).",
 "デュアルモノにはステレオ入力が必要です。Options → Audio/MIDI Settings で入力を2つ（例: 1と2）チェックしてください。"),("NO SIGNAL","信号なし"),
("Auto Gain is listening: play as you normally do, including your loudest parts, for a few seconds. Click to cancel.",
 "オートゲインが聴いています：いつもどおり、一番強く弾く部分も含めて数秒弾いてください。クリックでキャンセル。"),
("Auto Gain heard too little playing. Check the input and try again.",
 "演奏がほとんど聞こえませんでした。入力を確認して、もう一度試してください。"),
("Auto Gain is on: this gain is added to the Input knob so your guitar hits the amps at the level they are set up for. Click to learn again or turn it off.",
 "オートゲインがオン：アンプが想定している入力レベルになるよう、このゲインがInputつまみに足されています。クリックで再学習またはオフ。"),
("Auto Gain: click, then play for a few seconds. SKUNK sets the input level for your guitar and interface.",
 "オートゲイン：クリックして数秒弾くと、ギターとオーディオインターフェースに合わせて入力レベルを自動で設定します。"),
("Pedals run left to right into the amp. Drag a pedal to another slot to move it; click its name to change it; x removes it.",
 "ペダルは左から右へ、アンプに向かってつながります。ドラッグで別のスロットへ移動、名前をクリックで変更、x で削除。"),
("SLOT %1","スロット %1"),
("Play a single string","弦を1本だけ弾いてください"),
("Moving mic %1 (click a mic to select it)","マイク %1 を移動中（マイクをクリックで選択）"),
("Mic placement works with\nthe built-in cabinets","マイク配置は内蔵キャビネットで\n使えます"),
("Both mics off: the cabinet as it is","マイクなし：キャビの素の音"),
("Turn right to mix in mic B","右に回すとマイクBを混ぜます"),
("Drag the cabinet or the room mics.","キャビや部屋マイクをドラッグして動かせます。"),
("The room is off: turn on ROOM to hear it. You can place the cabinet now.","部屋は切です。ROOM を入れると聞こえます。キャビの置き場所は先に決めておけます。"),
("Line Out has no cabinet, so the room isn't used.","Line Out はキャビがないので、部屋は使いません。"),
("Room mics on / off","部屋マイクのオン／オフ"),
("Choose a built-in cabinet (not Custom IR / Line Out) to use the mics.","マイクを使うには内蔵キャビネット（Custom IR / Line Out 以外）を選んでください。"),
("PAUSED to protect your audio driver: the CPU can't keep up at this buffer size. Retrying shortly; a larger buffer size fixes it.",
 "オーディオドライバー保護のため一時停止中：このバッファサイズではCPUが追いつきません。まもなく再開を試みます。バッファサイズを大きくすると解決します。"),
("No model loaded: click LOAD MODEL and choose a .nam file","モデル未読み込み：「モデル読込」から .nam ファイルを選んでください"),
("No preset","プリセットなし"),("No saved presets","保存したプリセットはありません"),
("Load a cabinet impulse response","キャビネットのインパルスレスポンスを読み込む"),("Load a NAM capture","NAMキャプチャを読み込む"),
("Save preset","プリセットを保存"),("Name for this setting:","この設定の名前："),
("Delete preset","プリセットを削除"),("Delete \"%1\"?","「%1」を削除しますか？"),
("MIDI footswitch","MIDIフットスイッチ"),
("Program Change 1, 2, 3... loads your presets in name order (name them \"01 Clean\", \"02 Crunch\"... to choose the order). Click Learn, then press the footswitch (or move the expression pedal).",
 "プログラムチェンジ 1, 2, 3... で、プリセットを名前順に読み込みます（順番は「01 Clean」「02 Crunch」…のように名前で決められます）。「学習」を押してから、フットスイッチを踏んで（またはエクスプレッションペダルを動かして）ください。"),
("press a switch...","スイッチを押してください..."),
("MIDI inputs: %1","MIDI入力：%1"),("none found (plug in your controller)","見つかりません（コントローラーを接続してください）"),
("Last message: %1","最後のメッセージ：%1"),("Footswitch actions (MIDI CC)","フットスイッチの割り当て（MIDI CC）"),
("Next preset","次のプリセット"),("Previous preset","前のプリセット"),("Pedal %1 on/off","ペダル%1 オン／オフ"),
("Tuner","チューナー"),("Wah pedal (expression)","ワウペダル（エクスプレッション）"),
("no IR loaded","IR未読み込み"),
("SKUNK %1 is available (this is v%2)","SKUNK %1 が公開されています（現在は v%2）"),
("Source code","ソースコード"),("Turn off update check","アップデート確認をオフにする"),("Turn on update check","アップデート確認をオンにする"),
("ABOUT_TEXT",
 "ギターアンプ・シミュレーター\nCopyright (C) 2026 mackie1985\n\n"
 "SKUNK は GNU Affero General Public License v3 のフリーソフトウェアです。無保証です。"
 "このライセンスの条件のもとで再配布・改変できます。\n\n"
 "ソースコード：%1\n\n"
 "アップデート確認：1日1回、GitHub に最新リリースの番号を問い合わせます（あなたの情報は送信しません）。現在は%2です。\n\n"
 "JUCE を使用しています。VST は Steinberg Media Technologies GmbH の登録商標、ASIO は同社の商標です。"
 "アンプメーカーの名前は各社の商標で、モデル化した音を説明するためだけに使っています。SKUNK はそれらの会社と提携・承認の関係にありません。"),
("ABOUT_ON","オン"),("ABOUT_OFF","オフ"),
]
def esc(s):
    out=[]
    for b in s.encode('utf-8'):
        c=chr(b)
        if b<128 and c not in '"\\\n': out.append(c)
        elif c=='\n': out.append('\\n')
        elif c=='"': out.append('\\"')
        elif c=='\\': out.append('\\\\')
        else: out.append('\\%03o'%b)
        # a digit right after an octal escape: close the literal so no compiler reads it as part of it
        if b >= 128: pass
        elif c.isdigit() and len(out) >= 2 and out[-2].startswith('\\') and out[-2][1:].isdigit(): out.insert(len(out)-1, '" "')
    return '"'+''.join(out)+'"'
lines=[]
for en,ja in JA:
    lines.append('        { %s,\n          %s },'%(esc(en),esc(ja)))
open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','Source','LangTable.inc'),'w').write('\n'.join(lines)+'\n')
print(len(JA), 'strings -> Source/LangTable.inc')
