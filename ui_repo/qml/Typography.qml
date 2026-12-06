pragma Singleton
import QtQuick
import QtQml

// Shared typography tokens — font families + a small size scale. Replace with
// Figma-exported type tokens. (Sizes are the ones graph_algo already uses.)
QtObject {
    id: tokens
    // Brand fonts bundled with the module. Every face is loaded through a
    // FontLoader (one per file), registering it with the application font
    // database. Faces of a family share one family name — pick a face at the
    // use-site with font.weight / font.italic:
    //   • SST (sans): Light 300 · Roman 400 · Medium 500 · Bold 700 · Heavy 900
    //     (+ italics), plus a Condensed sub-style.
    //   • OfficinaSerITCStd (CFF serif): Book 400 · Medium 500 · Bold 700
    //     (+ Book italic).
    // Loaded on first use of this singleton; the Instantiator keeps them alive.
    readonly property var _fontFiles: [
        "SST-Light.ttf", "SST-Roman.ttf", "SST-Italic.ttf", "SST-Medium.ttf", "SST-MediumItalic.ttf",
        "SST-Bold.ttf", "SST-Heavy.ttf", "SST-Condensed.ttf", "SST-CondensedMd.ttf", "SST-CondensedBd.ttf",
        "OfficinaSerITCStd-Book.otf", "OfficinaSerITCStd-BookIta.otf", "OfficinaSerITCStd-Medium.otf", "OfficinaSerITCStd-Bold.otf"
    ]
    property Instantiator _fontLoader: Instantiator {
        model: tokens._fontFiles
        delegate: FontLoader {
            required property string modelData
            source: Qt.resolvedUrl("fonts/" + modelData)
        }
    }

    readonly property string family: Qt.application.font.family   // system default UI font
    readonly property string mono:   "Consolas"
    readonly property string sst:    "SST"                // brand UI sans
    readonly property string cff:    "OfficinaSerITCStd"  // brand body serif (CFF)

    readonly property int title:   18   // window / page title
    readonly property int heading: 15   // section heading
    readonly property int body:    13   // default control / label text
    readonly property int small:   12   // dense labels
    readonly property int caption: 11   // hints / captions
}
