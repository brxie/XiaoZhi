import java.lang.reflect.*;
import java.util.*;
import java.util.function.BiFunction;

import cn.hutool.json.JSONObject;
import cn.hutool.json.JSONUtil;
import org.springframework.http.*;
import org.springframework.web.client.*;
import xiaozhi.modules.agent.dto.*;
import xiaozhi.modules.agent.entity.AgentChatHistoryEntity;
import xiaozhi.modules.agent.vo.AgentInfoVO;
import xiaozhi.modules.agent.service.*;
import xiaozhi.modules.agent.service.impl.AgentChatSummaryServiceImpl;
import xiaozhi.modules.device.entity.DeviceEntity;
import xiaozhi.modules.device.service.DeviceService;
import xiaozhi.modules.llm.service.impl.OpenAIStyleLLMServiceImpl;
import xiaozhi.modules.model.service.ModelConfigService;
import xiaozhi.modules.model.entity.ModelConfigEntity;

/** Exercise the deployed save path without a real database or an external request. */
public class SummaryRegression {
    static <T> T service(Class<T> type, BiFunction<String, Object[], Object> handler) {
        return type.cast(Proxy.newProxyInstance(type.getClassLoader(), new Class<?>[]{type},
                (p, method, args) -> handler.apply(method.getName(), args)));
    }
    static void inject(Object object, String name, Object value) throws Exception {
        Field field = object.getClass().getDeclaredField(name);
        field.setAccessible(true);
        field.set(object, value);
    }
    static void check(boolean ok) {
        if (!ok) throw new AssertionError();
    }
    static class Endpoint extends RestTemplate {
        String reply = "";
        boolean otherProvider;
        int calls;
        public <T> ResponseEntity<T> exchange(String url, HttpMethod method, HttpEntity<?> entity,
                Class<T> target, Object... args) {
            var body = (Map<?,?>) entity.getBody();
            check(body.containsKey(otherProvider ? "max_tokens" : "max_completion_tokens"));
            check(!body.containsKey(otherProvider ? "max_completion_tokens" : "max_tokens"));
            calls++;
            if (reply.isEmpty()) throw new HttpClientErrorException(HttpStatus.BAD_REQUEST);
            return ResponseEntity.ok(target.cast(reply));
        }
    }
    static String completion(String text, String finish) {
        return JSONUtil.toJsonStr(Map.of("choices", List.of(Map.of(
                "finish_reason", finish, "message", Map.of("content", text)))));
    }
    public static void main(String[] args) throws Exception {
        var config = new JSONObject().set("base_url", "https://api.openai.com/v1")
                .set("api_key", "test").set("model_name", "gpt-5.4-mini");
        var model = new ModelConfigEntity();
        model.setConfigJson(config);
        var models = service(ModelConfigService.class, (name, a) -> model);
        var llm = new OpenAIStyleLLMServiceImpl();
        var endpoint = new Endpoint();
        inject(llm, "modelConfigService", models);
        inject(llm, "restTemplate", endpoint);
        var agent = new AgentInfoVO();
        agent.setMemModelId("Memory_mem_local_short");
        agent.setSlmModelId("summary-model");
        agent.setSummaryMemory("existing memory");
        int[] writes = {0};
        var agents = service(AgentService.class, (name, a) -> {
            if (name.equals("getAgentById")) return agent;
            if (name.equals("updateAgentById")) {
                writes[0]++;
                agent.setSummaryMemory(((AgentUpdateDTO)a[1]).getSummaryMemory());
                return null;
            }
            throw new AssertionError(name);
        });
        var event = new AgentChatHistoryEntity();
        event.setMacAddress("test-device"); event.setAgentId("test-agent");
        var msg = new AgentChatHistoryDTO();
        msg.setChatType((byte) 1); msg.setContent("I like pears");
        var history = service(AgentChatHistoryService.class,
                (name,a) -> name.equals("getOne") ? event : List.of(msg));
        var device = new DeviceEntity(); device.setAgentId("test-agent");
        var devices = service(DeviceService.class, (name,a) -> device);
        var titles = service(AgentChatTitleService.class, (name,a) -> null);
        var app = new AgentChatSummaryServiceImpl(history, agents, titles, devices, llm, models);
        for (String invalid : List.of("", "{}", completion("", "stop"),
                completion("partial memory", "length"), completion("生成总结失败，请稍后重试", "stop"))) {
            endpoint.reply = invalid;
            check(!app.generateAndSaveChatSummary("test-session"));
            check(writes[0]==0 && agent.getSummaryMemory().equals("existing memory"));
        }
        check(endpoint.calls == 5);
        endpoint.reply = completion("Likes pears", "stop");
        check(app.generateAndSaveChatSummary("test-session"));
        check(writes[0]==1 && agent.getSummaryMemory().equals("Likes pears"));
        check("Likes pears".equals(llm.generateTitle("I like pears", "summary-model")));
        endpoint.otherProvider = true;
        config.set("base_url","https://example.test/v1").set("model_name","other-model");
        check("Likes pears".equals(llm.generateSummaryWithModel("I like pears", "other-model")));
        System.out.println("PASS: failed, blank and incomplete summaries preserve memory; good summaries and titles work; other providers retain their token parameter.");
    }
}
