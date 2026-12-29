#pragma once
#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "ArcExamplesCommandlet.generated.h"

/** Used only by the isolated build project, never by either Blueprint at runtime. */
UCLASS()
class UArcExamplesCommandlet final : public UCommandlet
{
    GENERATED_BODY()
public:
    UArcExamplesCommandlet();
    virtual int32 Main(const FString& Params) override;
};
