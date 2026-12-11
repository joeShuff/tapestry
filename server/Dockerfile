FROM python:3.12-slim

ARG TAPESTRY_VERSION=dev
ENV TAPESTRY_VERSION=${TAPESTRY_VERSION} \
    PYTHONDONTWRITEBYTECODE=1 \
    PYTHONUNBUFFERED=1 \
    PORT=8080 \
    DATA_DIR=/data

WORKDIR /app
COPY requirements.txt .
RUN pip install --no-cache-dir -r requirements.txt
COPY . .

VOLUME ["/data"]
EXPOSE 8080
CMD ["python", "server.py"]

LABEL org.opencontainers.image.source="https://github.com/joeShuff/tapestry" \
      org.opencontainers.image.description="Tapestry server: shared audio library for multiple players" \
      org.opencontainers.image.licenses="MIT"
