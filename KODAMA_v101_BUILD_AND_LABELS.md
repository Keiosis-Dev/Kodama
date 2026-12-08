# Kodama v1.01 — build reliability and labels

- Enable the pinned upstream CI Maven Central mirror (Google-hosted) without removing normal repositories.
- Retry preflight Gradle tasks once only on recognized transient transport errors; retain logs for both attempts. No retry for ordinary Kotlin errors or missing artifacts.
- Update product-facing Android labels using an allowlist; preserve credits, licenses, links and notification IDs.
- Includes v1.00 firmware and gold dialog changes and v0.99 RAM and resume fixes.
- Original failed Gradle log unavailable; no confirmed root cause. Android compilation, dialog appearance, firmware and audio/video timing need device testing.
