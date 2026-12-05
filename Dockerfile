FROM gcc:14 AS build
WORKDIR /app
COPY . .
RUN gcc -std=c11 -O2 -static -o server src/stack.c src/editor.c src/server.c

FROM alpine:3.20
WORKDIR /app
COPY --from=build /app/server .
COPY public ./public
RUN adduser -D app
USER app
EXPOSE 8080
CMD ["./server"]
