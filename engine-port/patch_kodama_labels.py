#!/usr/bin/env python3
"""Rename product-facing resources, preserving upstream attribution and identifiers."""
import pathlib
import re
import sys
import xml.etree.ElementTree as ET

NAMES = set('''app_notification_channel_name app_notification_channel_description app_notification_running welcome_description select_games_folder_description open_user_folder open_user_folder_description notification_no_directory_link share_log_description share_gpu_log_description manage_eden_data invalid_eden_backup log_filter_description driver_shader_wipe_dialog_message loader_error_memory_description banana_pack_import_working banana_pack_import_unavailable exefs_access_description'''.split())
ENTRY = re.compile(r'(<string\b[^>]*\bname="([^"\n]+)"[^>]*>)(.*?)(</string>)', re.S)

def patch(text):
    def replace(m):
        if m[2] not in NAMES: return m[0]
        # Preserve embedded URLs, markup and CDATA verbatim. Match only the product name.
        parts = re.split(r'(<[^>]+>|https?://[^\s<]+)', m[3])
        for i in range(0, len(parts), 2):
            parts[i] = re.sub(r'\bEden NX2\b', 'Kodama', parts[i])
        return m[1] + ''.join(parts) + m[4]
    return ENTRY.sub(replace, text)

def stage(root):
    res = root/'src/android/app/src/main/res'
    base = res/'values/strings.xml'
    if not base.is_file(): raise ValueError('Missing Android string resources')
    changes = {}
    for path in sorted(res.glob('values*/strings.xml')):
        old = path.read_text(); new = patch(old)
        if old != new:
            ET.fromstring(new)
            changes[path] = new
    for p, text in changes.items(): p.write_text(text)
    print(f'Kodama product labels updated in {len(changes)} resource files; credits and identifiers preserved')

if __name__ == '__main__':
    stage(pathlib.Path(sys.argv[1]))
