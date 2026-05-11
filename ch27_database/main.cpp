#include <drogon/drogon.h>
#include <drogon/orm/DbConfig.h>
#include <trantor/utils/Logger.h>

int main()
{
    // In a real app, pass connection params from environment or config file.
    const char *pgdb = getenv("PGDATABASE");
    const char *pgpw = getenv("PGPASSWORD");
    if (pgdb && pgpw) {
        const char *pguser = getenv("PGUSER");
        drogon::orm::PostgresConfig cfg;
        cfg.host             = "127.0.0.1";
        cfg.port             = 5432;
        cfg.databaseName     = pgdb;
        cfg.username         = pguser ? pguser : "postgres";
        cfg.password         = pgpw;
        cfg.connectionNumber = 4;
        cfg.name             = "default";
        cfg.isFast           = false;
        cfg.timeout          = -1.0;
        cfg.autoBatch        = false;
        drogon::app().addDbClient(cfg);
    } else {
        LOG_WARN << "PGDATABASE/PGPASSWORD not set — DB disabled";
    }

    drogon::app()
        .addListener("0.0.0.0", 8080)
        .setThreadNum(4)
        .run();
    return 0;
}
