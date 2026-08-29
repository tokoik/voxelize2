# voxelize2

## 1. 概要

このプログラムは、OpenGL のフレームバッファオブジェクト (FBO)、デプステクスチャ、およびシャドウマッピングのハードウェア比較機能を利用して、3次元ポリゴンモデルを 6 方向（±X, ±Y, ±Z）からレンダリングしたデプスバッファの論理積を求め、ボクセルデータへ変換（ボクセル化: solid voxelization）する手法を学ぶためのサンプルプログラムです。本プログラムは、以下のブログ記事の解説に対応しています。

- [デプスバッファを使ったボクセル化](https://tokoik.github.io/blog/資料/2009/10/15/glsl.html)

6方向から生成したデプステクスチャをマルチテクスチャとして GLSL シェーダ（`voxelize.vert`, `voxelize.frag`）に渡し、クリッピング空間全体をサンプリングするポリゴンを描画して `shadow2D()` による論理積を計算します。実行後は生成したボクセルデータを 5 秒周期で順次断面スライス表示します。

## 2. 対応環境

- **Windows**: Visual Studio 2019 以降 / CMake 3.22 以降
- **macOS**: Xcode 12 以降 / CMake 3.22 以降
- **Linux (Ubuntu 等)**: GCC / Clang / CMake 3.22 以降

## 3. ビルド手順

### 3.1 Windows (Visual Studio)

```powershell
cmake -B build
cmake --build build --config Release
```

### 3.2 Linux (Ubuntu)

必要なパッケージをインストールした上でビルドします。

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake libgl1-mesa-dev libglu1-mesa-dev freeglut3-dev libglew-dev
cmake -B build
cmake --build build
```

### 3.3 macOS (Xcode)

```bash
cmake -B build -G Xcode
cmake --build build --config Release
```

## 4. 起動方法

ビルド完了後、生成された実行ファイルを実行します。

```powershell
./build/Release/voxelize2.exe
```

## 5. 操作方法

- 起動すると、初期化時に 6 方向からのデプステクスチャ作成と GLSL シェーダによるボクセル化処理（256x256x256）が行われます。
- ボクセル化完了後、時間経過に伴って Z 軸方向の断面スライス（256x256 ピクセル）が順次アニメーション表示されます。
- ウィンドウを閉じるかコンソールで `Ctrl+C` を押すと終了します。

## 6. プログラムの解説

### 6.1 6 方向からのデプステクスチャ生成

視線の方向を切り替えながら、各軸の正負方向について FBO を用いてデプステクスチャを生成します。テクスチャの比較モードには `GL_COMPARE_R_TO_TEXTURE` を設定します。

```cpp
/* デプステクスチャを割り当てる */
glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, vp[j][0], vp[j][1], 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_BYTE, NULL);
glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_R_TO_TEXTURE);
glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, tfunc[k]);
```

### 6.2 GLSL によるデプステクスチャの論理積

バーテックスシェーダでクリッピング空間の位置を $[0, 1]$ のテクスチャ座標空間へ変換し、フラグメントシェーダで `shadow2D()` を用いて 5 つのデプステクスチャをサンプリングして積（論理積）を計算します。

```glsl
// voxelize.vert
#version 120
varying vec3 position;

void main(void)
{
  gl_Position = ftransform();
  position = (gl_Position.xyz / gl_Position.w) * 0.5 + 0.5;
}
```

```glsl
// voxelize.frag
#version 120
uniform sampler2DShadow yzxn, yzxp, zxyn, zxyp, xyzn;
varying vec3 position;

void main(void)
{
  gl_FragColor = shadow2D(yzxn, position.yzx)
               * shadow2D(yzxp, position.yzx)
               * shadow2D(zxyn, position.zxy)
               * shadow2D(zxyp, position.zxy)
               * shadow2D(xyzn, position);
}
```
