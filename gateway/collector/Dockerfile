FROM python:3.12-slim

WORKDIR /app
COPY modbus_tcp.py collector.py ./

# Run as an unprivileged user
RUN useradd --no-create-home --uid 10001 collector
USER collector

CMD ["python", "-u", "collector.py"]
