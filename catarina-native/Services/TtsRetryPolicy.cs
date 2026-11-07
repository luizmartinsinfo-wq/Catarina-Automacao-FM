using System.Net;

namespace Catarina.Native.Services;

public static class TtsRetryPolicy
{
    // Only transient service failures should be retried. Invalid API keys,
    // unsupported voices and malformed requests must fail immediately.
    public static bool IsTransient(HttpStatusCode? status) => status is null ||
        status == HttpStatusCode.RequestTimeout ||
        status == HttpStatusCode.TooManyRequests ||
        status == HttpStatusCode.InternalServerError ||
        status == HttpStatusCode.BadGateway ||
        status == HttpStatusCode.ServiceUnavailable ||
        status == HttpStatusCode.GatewayTimeout;

    public static TimeSpan Delay(HttpStatusCode? status) =>
        status == HttpStatusCode.TooManyRequests
            ? TimeSpan.FromSeconds(4)
            : TimeSpan.FromMilliseconds(1500);
}
