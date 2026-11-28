# SKUNK

ギターアンプシミュレーター（VST3 / AU / AAX プラグイン ＋ スタンドアロンアプリ）。
アンプは差し替え式で、1台目は 1987年の Silver Jubilee（2555）に倣ったモデル **Silver 25/55** です。

> Marshall 社とは関係のない非公式プロジェクトです。公開されている回路情報をもとに音の特徴を近似しています。

## 中身

```
Source/
  amps/            アンプモデル（JUCE非依存のC++）
    AmpModel.h       全アンプ共通のインターフェース
    AmpRegistry.cpp  アンプ一覧（ここに追加する）
    JubileeModel.*   Silver 25/55
  dsp/             共通部品：Web Audio 互換フィルタ、コンプ／ゲート、キャビネット
  PluginProcessor.*  信号の流れ、パラメータ、アンプ切り替え（30msクロスフェード）
  PluginEditor.*     UI（選んだアンプのパラメータから自動でパネルを組み立て）
tests/
  render_test.cpp       DSPだけをオフラインで鳴らすテスト（JUCE不要）
  plugin_host_test.cpp  プラグイン本体を画面なしで鳴らし、UIの画像も書き出すテスト
```

信号の流れ：

`入力（モノラル化）→ Input → ノイズゲート → 4倍オーバーサンプリング → アンプモデル → ダウンサンプリング → キャビネット → Output → リミッター → L/R出力`

## ビルド

必要なもの：CMake 3.22 以上と C++17 コンパイラ。JUCE（9.0.6）は初回の設定時に自動でダウンロードされます。手元の JUCE を使う場合は `-DJUCE_PATH=...` を指定してください。

### Windows（Visual Studio 2022）
```bat
cmake -B build -G "Visual Studio 17 2022"
cmake --build build --config Release --target Skunk_All
```

### macOS（Xcode）
```sh
cmake -B build -G Xcode
cmake --build build --config Release --target Skunk_All
```

### Linux
```sh
sudo apt install libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev \
                 libxext-dev libxi-dev libfreetype-dev libfontconfig1-dev
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --target Skunk_All
```

できあがるもの（`build/Skunk_artefacts/Release/`）：

| 形式 | 置き場所 |
|---|---|
| VST3 | Windows `C:\Program Files\Common Files\VST3\` ／ macOS `~/Library/Audio/Plug-Ins/VST3/` |
| AU（macOSのみ） | `~/Library/Audio/Plug-Ins/Components/` |
| Standalone | そのまま起動できます |

**手元にビルド環境がない場合：** このフォルダを GitHub に push すると、`.github/workflows/build.yml` が Windows／macOS／Linux 向けを自動でビルドします。できたものは Actions 画面の Artifacts からダウンロードできます。

## スタンドアロンの使い方

1. 起動したら **Options → Audio/MIDI Settings** を開き、オーディオインターフェースとギターをつないだ入力チャンネルを選びます。
2. 起動直後は、ハウリング防止のため入力がミュートされていることがあります。画面上部の表示から解除してください。
3. 遅延を減らすには、バッファサイズを 64〜128 にします。

## AAX（Pro Tools）

AAX のビルドには Avid の AAX SDK が必要です。Avid の開発者アカウントを作って SDK をダウンロードし、次のように指定します。

```sh
cmake -B build -DAAX_SDK_PATH=/path/to/aax-sdk
```

- 署名なしの AAX が動くのは **Pro Tools Developer** だけです。
- 通常の Pro Tools で動かすには、PACE の開発者契約を結び、`wraptool` で署名する必要があります。これは Avid／PACE との契約が前提で、このリポジトリだけでは完結しません。

## アンプの追加方法

1. `Source/amps/` に新しいクラスを作ります。

```cpp
// Source/amps/PlexiModel.h
#pragma once
#include "AmpModel.h"
#include "../dsp/Filters.h"

namespace amp {
class PlexiModel : public AmpModel
{
public:
    std::string id() const override          { return "plexi"; }   // パラメータIDの接頭辞。公開後は変えない
    std::string name() const override        { return "Plexi 50"; }
    std::string description() const override { return "Non-master-volume 50W"; }
    std::vector<ParamSpec> params() const override
    {
        return { ParamSpec::knob ("volume", "VOLUME I", 6.0f),
                 ParamSpec::knob ("treble", "TREBLE", 5.0f),
                 ParamSpec::choice ("ch", "CHANNEL", { "NORMAL", "BRIGHT", "JUMPED" }, 2) };
    }
    void prepare (double fs, int) override { /* fs = 4倍オーバーサンプリング後のレート */ }
    void reset() override {}
    void setParam (int index, float value) override { p[index] = value; }
    void process (float* s, int n) noexcept override { /* モノラル・その場で書き換え */ }
private:
    float p[3] {};
};
}
```

2. `AmpRegistry.cpp` の一覧の**末尾に**追加します。並び順は保存データに記録されるので、途中に挟まないでください。
3. `CMakeLists.txt` の `AMP_SOURCES` に `.cpp` を追加します。

これで、アンプ選択メニュー、ノブとスイッチのパネル、DAWのオートメーション、プリセット（`presets()` を書いた場合）が自動で用意されます。キャビネットの種類を増やすときは `dsp/Cabinet.h` を編集します。

注意：パラメータを追加すると、DAWから見えるパラメータ一覧も変わります。公開後は既存のIDを消したり名前を変えたりせず、追加だけにしてください。

## テスト

```sh
# DSPだけ（JUCE不要）
cmake -B build-test -DSKUNK_TESTS_ONLY=ON && cmake --build build-test
./build-test/amp_render_test in.f32 out.f32 0 mode=2 gain=8 cab=0

# プラグイン本体（プリセットごとの音を書き出し、UIの画像も出力）
cmake -B build -DSKUNK_HOST_TEST=ON && cmake --build build --target skunk_host_test
./build/skunk_host_test in.f32 out_ editor.png
```

`in.f32` と `out.f32` は 48kHz・モノラルの float32 生データです。

## ライセンスについて

- JUCE は AGPLv3 か商用ライセンスのどちらかで使います。クローズドソースで配布・販売する場合は、JUCE の最新のライセンス条件を確認してください。
- VST3 SDK と AAX SDK にも、それぞれ利用規約があります。
