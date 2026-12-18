# STEEPLECORE Firmware

自作キーボード組み立てキット **STEEPLECORE (TH-602)** のファームウェアソースコードリポジトリです。

製品の仕様や詳細な特徴についてはエレキット公式サイトをご覧ください。

---

## 製品・購入情報

| 項目 | 詳細・リンク |
| :--- | :--- |
| **製造・販売** | [エレキット コーポレートサイト](https://www.elekit.co.jp/) |
| **製品詳細** | [STEEPLECORE (TH-602) 製品情報](https://www.elekit.co.jp/product/TH-602) *(2026年9月18日公開)* |
| **公式通販** | [エレキットストア](https://www.elekit-store.com/) *(2026年9月23日 16:30〜 販売開始)* |
| **最速販売(オフライン)** | [TOKYO KEYBOARD EXPO 2026](https://tkx.yushakobo.jp/tkx2026/) *(2026年9月23日開催)* |

## 組み立て・書き込み

組み立てとファームウェア書き込みの手順は[ビルドガイド](https://www.elekit.co.jp/pages/TH-602-guide.php)をご覧ください。

## トラックボール／トラックパッドの切り替え

ファームウェアは1本で、両モジュールに対応しています。

- 初回起動時はトラックボールモードです
- 電源オン（リセット）時に **B** キーを1秒以上押し続けて離すとトラックボールモード、**P** キーを1秒以上押し続けて離すとトラックパッドモードで起動し、選択が保存されます
- どちらも押さずに起動した場合は、前回のモードで起動します

モジュールを交換したときは、交換後のモジュールに合わせて上記の操作でモードを切り替えてください。

---

## 使用モジュール

本ファームウェアは [ZMK](https://github.com/zmkfirmware/zmk) および以下のコミュニティモジュールを使用しています。

- [zmk-rgbled-widget](https://github.com/caksoylar/zmk-rgbled-widget)（caksoylar、MIT）
- [zmk-pmw3610-driver](https://github.com/badjeff/zmk-pmw3610-driver)（badjeff）
- [zmk-feature-zeroshift](https://github.com/te9no/zmk-feature-zeroshift)（te9no、MIT）

各モジュールのライセンスは、それぞれのリポジトリをご確認ください。
