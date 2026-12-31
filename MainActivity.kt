package com.asteria.studio

import android.net.Uri
import android.os.Bundle
import android.widget.Button
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AppCompatActivity
import java.io.File

class MainActivity : AppCompatActivity() {

    private lateinit var logView: TextView
    private var lastFrames: List<SelectedFrame> = emptyList()

    private val pickImages = registerForActivityResult(ActivityResultContracts.GetMultipleContents()) { uris: List<Uri> ->
        if (uris.isEmpty()) return@registerForActivityResult
        log("در حال بررسی و امتیازدهی ${uris.size} تصویر...")
        Thread {
            val ranked = FramePipeline.loadAndRankImages(this, uris)
            lastFrames = ranked
            runOnUiThread {
                if (ranked.isEmpty()) {
                    log("خطا: هیچ تصویر معتبری خوانده نشد.")
                } else {
                    log("آماده! واضح‌ترین تصویر: ${ranked.first().sourceLabel} (امتیاز وضوح: %.1f)".format(ranked.first().sharpness))
                }
            }
        }.start()
    }

    private val pickVideo = registerForActivityResult(ActivityResultContracts.GetContent()) { uri: Uri? ->
        if (uri == null) return@registerForActivityResult
        log("در حال استخراج فریم‌های کلیدی از ویدیو...")
        Thread {
            val ranked = FramePipeline.extractKeyframesFromVideo(this, uri, maxFrames = 12)
            lastFrames = ranked
            runOnUiThread {
                if (ranked.isEmpty()) {
                    log("خطا: استخراج فریم از ویدیو ناموفق بود.")
                } else {
                    log("استخراج ${ranked.size} فریم انجام شد. بهترین فریم: ${ranked.first().sourceLabel} (وضوح: %.1f)".format(ranked.first().sharpness))
                }
            }
        }.start()
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        val container = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(36, 48, 36, 48)
        }

        val title = TextView(this).apply {
            text = "Asteria 3D Studio v0.3"
            textSize = 22f
        }

        val subtitle = TextView(this).apply {
            text = NativeBridge.getEngineVersion()
            setPadding(0, 8, 0, 24)
        }

        val btnImages = Button(this).apply { text = "۱. انتخاب تصاویر" }
        val btnVideo = Button(this).apply { text = "۲. انتخاب ویدیو" }
        val btnGlb = Button(this).apply { text = "۳. ساخت فایل GLB واقعی (آفلاین روی گوشی)" }
        val btnZip = Button(this).apply { text = "۴. خروجی بسته Dataset ZIP (برای بازسازی باکیفیت COLMAP)" }

        logView = TextView(this).apply {
            text = "وضعیت: آماده برای شروع.\n"
            setPadding(0, 28, 0, 0)
        }

        btnImages.setOnClickListener { pickImages.launch("image/*") }
        btnVideo.setOnClickListener { pickVideo.launch("video/*") }

        btnGlb.setOnClickListener {
            val best = lastFrames.firstOrNull()
            if (best == null) {
                log("اول تصاویر یا ویدیو را انتخاب کن.")
                return@setOnClickListener
            }
            val outFile = File(getExternalFilesDir(null), "asteria_model_${System.currentTimeMillis()}.glb")
            log("در حال ساخت GLB واقعی در: ${outFile.name} ...")
            Thread {
                val ok = FramePipeline.buildGlbFromBitmap(best.bitmap, outFile)
                runOnUiThread {
                    if (ok) {
                        log("موفق! فایل GLB ذخیره شد:\n${outFile.absolutePath} (${outFile.length() / 1024} KB)")
                    } else {
                        log("خطا در تولید GLB.")
                    }
                }
            }.start()
        }

        btnZip.setOnClickListener {
            if (lastFrames.isEmpty()) {
                log("اول تصاویر یا ویدیو را انتخاب کن.")
                return@setOnClickListener
            }
            val outZip = File(getExternalFilesDir(null), "asteria_dataset_${System.currentTimeMillis()}.zip")
            log("در حال ساخت Dataset ZIP ...")
            Thread {
                val ok = FramePipeline.exportDatasetZip(lastFrames, outZip)
                runOnUiThread {
                    if (ok) {
                        log("موفق! بسته آماده ارسال به GitHub Actions / COLMAP:\n${outZip.absolutePath}")
                    } else {
                        log("خطا در ساخت Dataset ZIP.")
                    }
                }
            }.start()
        }

        container.addView(title)
        container.addView(subtitle)
        container.addView(btnImages)
        container.addView(btnVideo)
        container.addView(btnGlb)
        container.addView(btnZip)
        container.addView(ScrollView(this).apply { addView(logView) })

        setContentView(container)
    }

    private fun log(message: String) {
        logView.append("\n• $message")
    }
}
