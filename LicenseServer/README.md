# V-Optimizer V2 — Cloud License Server & HWID Lock Manager

Authentication server and administrative dashboard for **V-Optimizer V2** (`https://vxauthreal21.vercel.app`).

---

## Architecture (Vercel Serverless + Persistent Storage)

- `api/index.js` — Single unified Vercel Serverless Function handling `/api/verify` and `/api/admin` (routed via `vercel.json` `rewrites`).
- `routes/verify.js` — Client authentication + 1-HWID auto-lock / verification.
- `routes/admin.js` — Admin dashboard API (create user `+Rp 70.000`, reset HWID, ban/unban, delete, pause all, export/import).
- `lib/db.js` — Storage layer:
  - **Production (Recommended)**: Uses **Upstash Redis / Vercel KV** REST API (`KV_REST_API_URL` + `KV_REST_API_TOKEN` or `UPSTASH_REDIS_REST_URL` + `UPSTASH_REDIS_REST_TOKEN`) via native `fetch` (zero npm dependencies).
  - **Fallback**: Shared process memory + `/tmp/vortex_db.json` (ephemeral across cold starts) or local `db.json` when running locally.
- `public/index.html` — Dark-themed admin dashboard protected by login gate.

---

## Cara Setting & Deploy di Vercel (Agar User Baru Tersimpan Permanen)

1. **Buat Project / Upload folder `LicenseServer` ke Vercel**:
   - Di Vercel Dashboard -> **Add New... -> Project** (import repo, atau `vercel --prod` dari dalam folder `LicenseServer`).
   - Pastikan **Root Directory** mengarah ke `LicenseServer` (jika satu repo dengan project C++).
   - **Framework Preset**: `Other` (Build Command & Output Directory biarkan default).

2. **Pasang Database Persistent (Upstash Redis — Gratis)**:
   - Di halaman Project Vercel, buka tab **Storage** -> **Create Database** -> pilih **Upstash** / **Redis (Serverless KV)** (dari Marketplace, free tier cukup untuk puluhan ribu user).
   - Klik **Connect to Project** -> pilih project license server kamu -> connect ke **Production, Preview, Development**.
   - Vercel otomatis mengisi Environment Variables (`KV_REST_API_URL` & `KV_REST_API_TOKEN` atau `UPSTASH_REDIS_REST_URL` & `UPSTASH_REDIS_REST_TOKEN`).

3. **Set Environment Variables Admin (Opsional, di Settings -> Environment Variables)**:
   - `ADMIN_USER` = username admin dashboard (default: `admin`)
   - `ADMIN_PASS` = password admin dashboard (default: `vortex2026`)
   - `ADMIN_KEY` = secret token API (default: `vortex_admin_2026`)

4. **Redeploy**:
   - Buka tab **Deployments** -> klik **Redeploy** pada deployment terbaru (atau jalankan `vercel --prod` di folder `LicenseServer`) supaya Environment Variables aktif.
   - Setelah aktif, banner peringatan `/tmp` di dashboard akan hilang dan setiap user yang dibuat langsung terbaca oleh `V-Optimizer Pro.exe`.
