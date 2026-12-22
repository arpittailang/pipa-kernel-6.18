#!/usr/bin/env bash
# Bootstrap the self-hosted runner that builds libcodec2_client.
#
#   ./setup-runner.sh /home/me/aosp17 aosp_pipa-userdebug
#
# The workflow pins these labels and environment variables, so they must match
# exactly or the job stays queued forever:
#   runs-on: [self-hosted, linux, aosp17]
#   AOSP_ROOT  -> a tree containing build/envsetup.sh
#   AOSP_LUNCH -> a lunch target that exists in that tree
#
# This script only prepares and validates the host; installing the tree and the
# runner needs a token you generate from the repository settings.
set -euo pipefail

TREE="${1:-$HOME/aosp17}"
LUNCH_TARGET="${2:-aosp_pipa-userdebug}"
REPO_URL="https://github.com/arpittailang/pipa-kernel-6.18"
LABELS="self-hosted,linux,aosp17"

say() { printf '\n== %s\n' "$*"; }

say "1/4 host prerequisites"
need=(git curl python3 unzip zip patch bison flex)
missing=()
for c in "${need[@]}"; do
    command -v "$c" >/dev/null 2>&1 || missing+=("$c")
done
if ! command -v java >/dev/null 2>&1; then
    missing+=("jdk")
fi
if [ "${#missing[@]}" -gt 0 ]; then
    echo "missing: ${missing[*]}"
    echo "A tree build also normally needs: g++-multilib libssl-dev zlib1g-dev"
    echo "libncurses5 libxml2-utils lzop ccache"
    exit 1
fi
echo "ok"

say "2/4 disk space at $TREE"
mkdir -p "$TREE"
avail_gb=$(( $(df -Pk "$TREE" | awk 'NR==2 {print $4}') / 1024 / 1024 ))
echo "available: ${avail_gb} GB"
if [ "$avail_gb" -lt 250 ]; then
    echo "WARNING: a full Android 17 sync plus out/ usually needs 300-400 GB."
fi

say "3/4 Android 17 tree"
if [ ! -f "$TREE/build/envsetup.sh" ]; then
    cat <<EOF
no tree at $TREE yet. Initialise it first:

  cd $TREE
  repo init -u https://android.googlesource.com/platform/manifest -b android-17.0.0_r1
  repo sync -c -j\$(nproc) --force-sync

Then re-run this script to validate. It exits before doing anything else so a
half-synced tree cannot be mistaken for a usable one.
EOF
    exit 2
fi
echo "tree has build/envsetup.sh"

if grep -rqs "$LUNCH_TARGET" "$TREE/device" 2>/dev/null; then
    echo "lunch target '$LUNCH_TARGET' appears in the tree"
else
    echo "NOTE: '$LUNCH_TARGET' not found under $TREE/device."
    echo
    echo "A device target needs a vendor/device tree. libcodec2_client only needs"
    echo "platform sources, so a generic target works and avoids that dependency:"
    echo
    echo "  aosp_arm64-userdebug     (generic arm64, always present in AOSP)"
    echo
    echo "Use that if you synced plain AOSP, and pass the same value to the"
    echo "workflow's lunch_target input. Otherwise the build fails right after"
    echo "checkout on an unknown target."
fi

say "4/4 register the runner"
echo "Token (browser): $REPO_URL/settings/actions/runners/new"
echo "Token (gh):      gh api -X POST repos/arpittailang/pipa-kernel-6.18/actions/runners/registration-token --jq .token"
echo
cat <<EOF
  ./config.sh --url $REPO_URL \\
              --token <TOKEN> \\
              --labels $LABELS \\
              --name aosp17-pipa \\
              --work _work \\
              --unattended

  echo 'export AOSP_ROOT=$TREE'          >> .env
  echo 'export AOSP_LUNCH=$LUNCH_TARGET' >> .env

  sudo ./svc.sh install "\$USER"
  sudo ./svc.sh start
  ./svc.sh status

Verify from any machine:
  gh api repos/arpittailang/pipa-kernel-6.18/actions/runners \\
     --jq '.runners[] | "\\(.name) \\(.status) \\(.labels[].name)"'
EOF
echo
echo "When the runner reports 'online', the queued libcodec2_client build starts"
echo "on its own and publishes libcodec2client_yuv.zip to codec2-client-output."
