FROM xiaozhi-web:custom-1795375418 AS original
FROM eclipse-temurin@sha256:c07bb82e004a166b5d3d63b84ad70e2e822f228505e2e0c0b8dfdc2890d22f13 AS build
WORKDIR /work
COPY --from=original /app/xiaozhi-esp32-api.jar app.jar
RUN jar xf app.jar BOOT-INF/lib BOOT-INF/classes && \
    cd BOOT-INF/classes/xiaozhi/modules && \
    echo '82db901af1e3e4b293df18ea0f3ecf49f9c6a5dcf346c65b1313c847c2217807  llm/service/impl/OpenAIStyleLLMServiceImpl.class' | sha256sum -c - && \
    echo '9c0991960676005b2874684d5226e7bd7129122dee8384631bf3dee6203f7d93  agent/service/impl/AgentChatSummaryServiceImpl.class' | sha256sum -c -
COPY *.java ./
RUN mkdir -p patch/BOOT-INF/classes tests && \
    javac --release 21 -encoding UTF-8 -parameters -cp 'BOOT-INF/classes:BOOT-INF/lib/*' \
        -processorpath BOOT-INF/lib/lombok-1.18.36.jar -d patch/BOOT-INF/classes *Impl.java && \
    javac --release 21 -proc:none -cp 'patch/BOOT-INF/classes:BOOT-INF/classes:BOOT-INF/lib/*' -d tests SummaryRegression.java && \
    java -cp 'tests:patch/BOOT-INF/classes:BOOT-INF/classes:BOOT-INF/lib/*' SummaryRegression && \
    jar uf app.jar -C patch BOOT-INF/classes/xiaozhi/modules
FROM original
COPY --from=build /work/app.jar /app/xiaozhi-esp32-api.jar
