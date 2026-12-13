    batch_env = "local8";
    main_skip = shadow_skip = "1";
    for (i=0; i<ARRAY_SIZE(skip); i++)
    {
        wrap_env=skip[i];
        assert(select_key(&dev) == (i==3 ? UINT64_C(0xe546173efe444a3e) : UINT64_C(0x9eaf17ddf7b5c7d4)));
        assert(dev.cull02_local && dev.wrap01_strict == (i==3));
    }
    wrap_env = "1_________________________________";
    assert(select_key(&dev)==UINT64_C(0x9eaf17ddf7b5c7d4) && !dev.wrap01_strict);
    wrap_env = "1";
    for (i=0;i<ARRAY_SIZE(skip);i++)
        for (j=0;j<ARRAY_SIZE(skip);j++)
        {
            bool ok = i==3 && j==3;
            main_skip=skip[i];
            shadow_skip=skip[j];
            assert(select_key(&dev)==(ok ? UINT64_C(0xe546173efe444a3e) : baseline));
            assert(dev.wrap01_strict == ok);
        }
    wrap_env = NULL;
