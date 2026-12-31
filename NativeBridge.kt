package com.asteria.studio

object NativeBridge {
    init {
        System.loadLibrary("asteria_native")
    }

    external fun getEngineVersion(): String
    external fun computeSharpness(lumaBytes: ByteArray, width: Int, height: Int): Double
    external fun exportHeightfieldGlb(
        outputPath: String,
        rgbaBytes: ByteArray,
        width: Int,
        height: Int,
        gridCols: Int,
        gridRows: Int,
        depthScale: Float,
        pngBytes: ByteArray?
    ): Boolean
}
