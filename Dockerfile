FROM gcc:14
WORKDIR /app
COPY main.cpp .
COPY web ./web
RUN g++ -std=c++17 -O2 -o rumahgadang main.cpp
CMD ["./rumahgadang"]
