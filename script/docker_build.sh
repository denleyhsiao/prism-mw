#!/usr/bin/env bash
set -euo pipefail

WORK_PATH="$(cd "$(dirname "$0")/.." && pwd)"
IMAGE_NAME="${IMAGE_NAME:-prism-mw}"

usage() {
  cat <<EOF
Usage: $(basename "$0") [OPTION]

Options:
  --run       Build runtime image and run all three prism-mw demos (default)
  --sdk       Build developer SDK image (${IMAGE_NAME}:sdk)
  --export    Build and export Linux SDK .tar.gz package into ./dist
  -h, --help  Show this help message
EOF
}

MODE="${1:---run}"

case "${MODE}" in
  --run)
    docker build --target runtime -t "${IMAGE_NAME}:latest" "${WORK_PATH}"
    docker run --rm "${IMAGE_NAME}:latest" prism-mw-static-demo
    docker run --rm "${IMAGE_NAME}:latest" prism-mw-style-demo
    docker run --rm "${IMAGE_NAME}:latest" prism-mw-border-demo
    ;;
  --sdk)
    docker build --target sdk -t "${IMAGE_NAME}:sdk" "${WORK_PATH}"
    echo "Built SDK image: ${IMAGE_NAME}:sdk"
    ;;
  --export)
    mkdir -p "${WORK_PATH}/dist"
    docker build --target export --output "type=local,dest=${WORK_PATH}/dist" "${WORK_PATH}"
    echo "Exported Linux SDK archive(s) to ${WORK_PATH}/dist:"
    ls -lh "${WORK_PATH}/dist"
    ;;
  -h|--help)
    usage
    ;;
  *)
    echo "Unknown option: ${MODE}" >&2
    usage >&2
    exit 1
    ;;
esac
