#include <config.h>

#include <testutils.h>

#include "ch/ch_conf.h"
#include "ch/ch_monitor.h"
#include "ch/ch_process.h"

struct testInfo {
    char *infile;
    char *outfile;
    char *jsonfile;
    virCHDriver *driver;
    testCompareDomXML2XMLResult expectResult;
};

static int
testCompareXMLToXMLHelper(const void *data)
{
    const struct testInfo *info = data;

    return testCompareDomXML2XMLFiles(NULL, info->driver->xmlopt,
                                      info->infile, info->outfile,
                                      false, 0,
                                      info->expectResult);
}

static int
testCompareXMLToJSONHelper(const void *data)
{
    const struct testInfo *info = data;
    g_autoptr(virDomainObj) vm = NULL;
    g_autoptr(virDomainDef) def = NULL;
    const unsigned int parse_flags = 0;
    g_autofree char *json = NULL;

    if (info->expectResult != TEST_COMPARE_DOM_XML2XML_RESULT_SUCCESS)
        return EXIT_AM_SKIP;

    if (!(def = virDomainDefParseFile(info->infile, info->driver->xmlopt,
                                      NULL, parse_flags))) {
        return -1;
    }

    if (!(vm = virDomainObjNew(info->driver->xmlopt)))
        return -1;

    vm->def = g_steal_pointer(&def);

    if (virCHProcessPrepareDomain(vm) < 0)
        return -1;

    /* TODO: Call virCHMonitorBuildNetJson() over vm->def->nets and merge with
     * @json, somehow */
    if (virCHMonitorBuildVMJson(info->driver, vm->def, true, &json) < 0)
        return -1;

    return virTestCompareToFile(json, info->jsonfile);
}

static void
testRun(const char *name,
        virCHDriver *driver,
        int *ret,
        testCompareDomXML2XMLResult expectResult)
{
    g_autofree char *name_xml = g_strdup_printf("CH XML -> XML %s", name);
    g_autofree char *name_json = g_strdup_printf("CH XML -> JSON %s", name);
    struct testInfo info = { .driver = driver, .expectResult = expectResult };

    info.infile = g_strdup_printf("%s/chxmlconfdata/%s.xml",
                                  abs_srcdir, name);
    info.outfile = g_strdup_printf("%s/chxmlconfdata/%s-out.xml",
                                   abs_srcdir, name);
    info.jsonfile = g_strdup_printf("%s/chxmlconfdata/%s.json",
                                    abs_srcdir, name);

    virTestRunLog(ret, name_xml, testCompareXMLToXMLHelper, &info);
    virTestRunLog(ret, name_json, testCompareXMLToJSONHelper, &info);

    VIR_FREE(info.jsonfile);
    VIR_FREE(info.outfile);
    VIR_FREE(info.infile);
}


static int
mymain(void)
{
    int ret = 0;
    virCHDriver *driver = NULL;

    driver = g_new0(virCHDriver, 1);

    if (!(driver->caps = virCHDriverCapsInit())) {
        fprintf(stderr, "unable to initialize driver capabilities\n");
        goto cleanup;
    }

    if (!(driver->xmlopt = chDomainXMLConfInit(driver))) {
        fprintf(stderr, "unable to initialize driver XMLOPT\n");
        goto cleanup;
    }

#define DO_TEST_FULL(name, expectResult) \
    testRun(name, driver, &ret, expectResult)

#define DO_TEST(name) \
    DO_TEST_FULL(name, TEST_COMPARE_DOM_XML2XML_RESULT_SUCCESS)

#define DO_TEST_FAIL_PARSE(name) \
    DO_TEST_FULL(name, TEST_COMPARE_DOM_XML2XML_RESULT_FAIL_PARSE)

    DO_TEST("basic");

 cleanup:
    virObjectUnref(driver->xmlopt);
    virObjectUnref(driver->caps);
    g_free(driver);

    return ret == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

VIR_TEST_MAIN_PRELOAD(mymain, VIR_TEST_MOCK("chxmlconf"),
                              VIR_TEST_MOCK("virpci"))
