package com.asteria.studio

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.media.MediaMetadataRetriever
import android.net.Uri
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.FileOutputStream
import java.nio.ByteBuffer
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream

data class SelectedFrame(
    val bitmap: Bitmap,
    val sharpness: Double,
    val sourceLabel: String
)

object FramePipeline {

    fun loadAndRankImages(context: Context, uris: List<Uri>, maxSide: Int = 512): List<SelectedFrame> {
        val frames = mutableListOf<SelectedFrame>()
        for ((idx, uri) in uris.withIndex()) {
            val bmp = decodeScaledBitmap(context, uri, maxSide) ?: continue
            val sharpness = scoreSharpness(bmp)
            frames.add(SelectedFrame(bmp, sharpness, "img_${idx + 1}.png"))
        }
        return frames.sortedByDescending { it.sharpness }
    }

    fun extractKeyframesFromVideo(
        context: Context,
        videoUri: Uri,
        maxFrames: Int = 12,
        maxSide: Int = 512
    ): List<SelectedFrame> {
        val retriever = MediaMetadataRetriever()
        val frames = mutableListOf<SelectedFrame>()
        try {
            retriever.setDataSource(context, videoUri)
            val durationMs = retriever.extractMetadata(MediaMetadataRetriever.METADATA_KEY_DURATION)?.toLongOrNull() ?: 0L
            if (durationMs <= 0L) return emptyList()
            val stepUs = (durationMs * 1000L) / maxFrames.coerceAtLeast(1)
            for (i in 0 until maxFrames) {
                val timeUs = i * stepUs
                val raw = retriever.getFrameAtTime(timeUs, MediaMetadataRetriever.OPTION_CLOSEST_SYNC) ?: continue
                val scaled = scaleBitmap(raw, maxSide)
                if (scaled !== raw) raw.recycle()
                val sharpness = scoreSharpness(scaled)
                frames.add(SelectedFrame(scaled, sharpness, "frame_%03d.png".format(i + 1)))
            }
        } finally {
            retriever.release()
        }
        return frames.sortedByDescending { it.sharpness }
    }

    fun buildGlbFromBitmap(bitmap: Bitmap, outFile: File, gridSize: Int = 96, depthScale: Float = 0.35f): Boolean {
        val w = bitmap.width
        val h = bitmap.height
        val rgbaBuffer = ByteBuffer.allocate(w * h * 4)
        bitmap.copyPixelsToBuffer(rgbaBuffer)
        val rgbaBytes = rgbaBuffer.array()

        val pngStream = ByteArrayOutputStream()
        bitmap.compress(Bitmap.CompressFormat.PNG, 95, pngStream)
        val pngBytes = pngStream.toByteArray()

        return NativeBridge.exportHeightfieldGlb(
            outputPath = outFile.absolutePath,
            rgbaBytes = rgbaBytes,
            width = w,
            height = h,
            gridCols = gridSize,
            gridRows = gridSize,
            depthScale = depthScale,
            pngBytes = pngBytes
        )
    }

    fun exportDatasetZip(frames: List<SelectedFrame>, outZip: File): Boolean {
        return try {
            ZipOutputStream(FileOutputStream(outZip)).use { zos ->
                val meta = buildString {
                    appendLine("{")
                    appendLine("  \"generator\": \"Asteria 3D Studio v0.3\",")
                    appendLine("  \"frame_count\": ${frames.size}")
                    appendLine("}")
                }
                zos.putNextEntry(ZipEntry("metadata.json"))
                zos.write(meta.toByteArray(Charsets.UTF_8))
                zos.closeEntry()

                for (frame in frames) {
                    zos.putNextEntry(ZipEntry("images/${frame.sourceLabel}"))
                    val baos = ByteArrayOutputStream()
                    frame.bitmap.compress(Bitmap.CompressFormat.PNG, 95, baos)
                    zos.write(baos.toByteArray())
                    zos.closeEntry()
                }
            }
            true
        } catch (_: Exception) {
            false
        }
    }

    private fun scoreSharpness(bitmap: Bitmap): Double {
        val w = bitmap.width
        val h = bitmap.height
        val pixels = IntArray(w * h)
        bitmap.getPixels(pixels, 0, w, 0, 0, w, h)
        val luma = ByteArray(w * h)
        for (i in pixels.indices) {
            val c = pixels[i]
            val r = (c shr 16) and 0xFF
            val g = (c shr 8) and 0xFF
            val b = c and 0xFF
            luma[i] = ((0.299 * r + 0.587 * g + 0.114 * b).toInt().coerceIn(0, 255)).toByte()
        }
        return NativeBridge.computeSharpness(luma, w, h)
    }

    private fun decodeScaledBitmap(context: Context, uri: Uri, maxSide: Int): Bitmap? {
        val input = context.contentResolver.openInputStream(uri) ?: return null
        val raw = input.use { BitmapFactory.decodeStream(it) } ?: return null
        val scaled = scaleBitmap(raw, maxSide)
        if (scaled !== raw) raw.recycle()
        return scaled
    }

    private fun scaleBitmap(src: Bitmap, maxSide: Int): Bitmap {
        val w = src.width
        val h = src.height
        val maxDim = maxOf(w, h)
        if (maxDim <= maxSide) return src
        val ratio = maxSide.toFloat() / maxDim.toFloat()
        val nw = (w * ratio).toInt().coerceAtLeast(2)
        val nh = (h * ratio).toInt().coerceAtLeast(2)
        return Bitmap.createScaledBitmap(src, nw, nh, true)
    }
}
