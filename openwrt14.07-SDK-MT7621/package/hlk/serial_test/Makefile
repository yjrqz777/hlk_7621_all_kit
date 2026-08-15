#
# hua.shao@mediatek.com
#
# MTK Property Software.
#

include $(TOPDIR)/rules.mk

PKG_NAME:=serial_test
PKG_RELEASE:=1

include $(INCLUDE_DIR)/package.mk

PKG_BUILD_DIR:=$(BUILD_DIR)/serial_test

define Package/serial_test
	SECTION:= HLK Custom
	CATEGORY:=HLK Custom
	TITLE:=HLK Custom App
endef

define Package/serial_test/description
	HLK Custom Application
endef

define Build/Prepare
	mkdir -p $(PKG_BUILD_DIR)
	cp -rfd ./src/* $(PKG_BUILD_DIR)/
endef


define Package/serial_test/install
	$(INSTALL_DIR) $(1)/usr/bin
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/serial_test $(1)/usr/bin
endef

$(eval $(call BuildPackage,serial_test))
