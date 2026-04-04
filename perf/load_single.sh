#!/bin/bash

( for i in $(seq 1 6000); do echo "ud examples/user_data/data.json"; done; echo exit ) \
  | ../build/bin/user_client ../examples/config/user_config.json ../examples/config/client_config.json
