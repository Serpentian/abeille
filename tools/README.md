# Abeille trace-validation tools

Этот набор файлов запускает несколько узлов `abeille-raft`, объединяет их NDJSON-трассы
и затем прогоняет `RaftTrace.tla` через TLC.

## Что не меняется
Эти файлы рассчитаны на повторное использование существующих:
- `tools/trace_merger.py`
- `tools/tla_trace_validation.py`

## Конфиги

Есть два разных NDJSON-конфига.

### 1. `run_conf.ndjson`
Используется только для запуска реализации.

Поля:
- `workdir` — рабочая директория для запуска бинаря
- `binary` — путь до `abeille-raft`
- `duration_s` — сколько держать узлы запущенными
- `startup_delay_s` — пауза после старта всех узлов
- `node_start_gap_s` — пауза между стартами узлов
- `shutdown_grace_s` — сколько ждать после `SIGINT`
- `nodes` — список узлов:
  - `name`
  - `config` — путь до JSON-конфига узла
  - `trace` — путь до ожидаемого файла трассы

### 2. `conf.ndjson`
Используется только для TLA+ wrapper spec.

Минимальный вариант для сценариев без клиентских append:
- `Server`
- `Value` = `[]`
- `MaxElections`
- `MaxRestarts`

Если начнёшь валидировать сценарии с реальными log values, нужно заполнить `Value`
всеми значениями, которые могут появиться в трассе.

## Запуск

Из каталога `tools/`:

```bash
python3 pipeline.py \
  --run-config run_conf.ndjson \
  --tla-config conf.ndjson \
  --spec ../spec/RaftTrace.tla
```

Бесконечный прогон до первого несовпадения:

```bash
bash run_pipeline_until_fail.sh
```

## Что делает pipeline

1. Удаляет старые node traces
2. Удаляет `trace.ndjson`
3. Удаляет `abeille-raft.clock`
4. Пытается удалить snapshot-файлы, если они указаны в node-конфигах
5. Запускает узлы
6. Останавливает их через `SIGINT`
7. Склеивает локальные трассы в один файл
8. Запускает TLC на wrapper spec
