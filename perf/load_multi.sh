yes "examples/user_data/data.json" | head -n 50 | \
  parallel -j50 --delay 0.02 --line-buffer "
../build/bin/user_client ../examples/config/user_config.json ../examples/config/client_config.json <<'EOF'
ud {}
EOF"
