# Asteria 3D Studio v0.3 (Native Android + High-Quality Pipeline)

این پروژه شامل:
1. **اپ اندروید (`Kotlin + C++/NDK arm64-v8a`)**:
   - انتخاب چند تصویر یا ویدیو و استخراج فریم‌های کلیدی.
   - امتیازدهی وضوح (Sharpness / Laplacian variance) در C++ برای حذف فریم‌های تار.
   - تولید فایل واقعی **glTF 2.0 Binary (`.glb`)** شامل مش، نرمال، مختصات UV و تکسچر PNG تعبیه‌شده روی خود گوشی.
   - خروجی گرفتن بسته **`Dataset ZIP`** شامل فریم‌های واضح و `metadata.json`.
2. **GitHub Actions**:
   - `.github/workflows/build-apk.yml`: ساخت خودکار APK اندروید.
   - `.github/workflows/reconstruct-hq.yml`: خط لوله بازسازی SfM با `COLMAP` برای پروژه‌های سنگین و باکیفیت.

## نحوه ساخت APK با GitHub Actions
1. محتوای این ZIP را در یک مخزن (Repository) گیت‌هاب آپلود کن.
2. وارد تب **Actions** شو و **Build Asteria Android APK** را اجرا کن.
3. فایل `asteria-3d-studio-debug-apk` را دانلود و روی گوشی نصب کن.
